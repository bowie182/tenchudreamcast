// PS1 memory cards on the VMUs of the controller in port A: bu00 is slot 1,
// bu10 slot 2. A save is a VMU data file with icon and CRC.
//
// VMU names have 12 characters, the game's 20 ("BASLUS-00662000000" + title
// style + slot letter): they become PE1_U0A0.SAV, U or J for the release, the
// style, the letter, and a generation 0-2. A save is written as the next
// generation, read back, and only then is the old one deleted (KOS has no
// rename, and overwriting deletes first). If power goes in between, both exist
// and the newer one with a good CRC counts.
#include <dc/maple.h>
#include <dc/maple/vmu.h>
#include <dc/vmu_pkg.h>
#include <dc/vmufs.h>
#include <arch/timer.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <psyz.h>
#include <kernel.h>
#include "dc_card.h"

#define SAVE_BYTES 0x2000 // a PS1 block
#define SLOTS 15
#define BLOCK 512
#define PKG_HEADER (128 + 512) // one icon, no eyecatch
#define MAX_BLOCKS ((PKG_HEADER + SAVE_BYTES + BLOCK - 1) / BLOCK)
#define SAVE_BLOCKS 16 // what the game's saves take: their zero tail is not stored
#define PREVIEW_AT 0x100 // what the slot list reads of each file: within one block
#define PREVIEW_BYTES 0x80

typedef struct {
    volatile int changed; // a card was plugged in: report it out once
    int state;            // DcCard_State, -1 unknown
    uint64_t retry_us;    // unreadable: not again before this
    int listed;           // root, dir and fat are the card's
    vmu_root_t root;
    vmu_dir_t dir[256];
    uint16_t fat[BLOCK / 2];
    short slot[SLOTS]; // dir entry of each slot's save, -1 none
} Card;
static Card cards[2] = {{.state = -1}, {.state = -1}};
static uint8_t file_buf[MAX_BLOCKS * BLOCK] __attribute__((aligned(32)));
static uint8_t check_buf[MAX_BLOCKS * BLOCK] __attribute__((aligned(32)));
static char region = 'U';

static maple_device_t* device(int port) {
    maple_device_t* dev = maple_enum_dev(0, port + 1);
    return dev && (dev->info.functions & MAPLE_FUNC_MEMCARD) ? dev : NULL;
}

static void attached(maple_device_t* dev, void* data) {
    (void)data;
    if (dev->port == 0 && (dev->unit == 1 || dev->unit == 2))
        cards[dev->unit - 1].changed = 1;
}

static int formatted(const vmu_root_t* r) {
    for (int i = 0; i < 16; i++)
        if (r->magic[i] != 0x55)
            return 0;
    return r->fat_size == 1 && r->dir_size && r->dir_size <= sizeof(cards[0].dir) / BLOCK &&
           r->blk_cnt <= BLOCK / 2;
}

int DcCard_State(int port) {
    static int registered;
    if (!registered) {
        registered = 1;
        maple_attach_callback(MAPLE_FUNC_MEMCARD, attached, NULL);
        cards[0].changed = cards[1].changed = 0;
    }
    Card* c = &cards[port];
    maple_device_t* dev = device(port);
    if (!dev || c->changed) {
        c->changed = 0;
        c->state = -1;
        c->retry_us = 0;
        c->listed = 0;
        return 0;
    }
    if (c->state < 0) {
        uint64_t now = timer_us_gettime64();
        if (now < c->retry_us)
            return 0;
        vmufs_mutex_lock();
        int read = vmufs_root_read(dev, &c->root);
        vmufs_mutex_unlock();
        if (read < 0) {
            c->retry_us = now + 1000000;
            return 0;
        }
        c->state = formatted(&c->root) ? 1 : 2;
    }
    return c->state;
}

// ===== Names =====
typedef struct { int style, letter, gen; } SaveName;
static int name_parse(const char* f, SaveName* n) {
    if (memcmp(f, "PE1_", 4) || memcmp(f + 8, ".SAV", 4) || f[4] != region || f[5] < '0' ||
        f[5] > '9' || f[6] < 'A' || f[6] >= 'A' + SLOTS || f[7] < '0' || f[7] > '2')
        return 0;
    *n = (SaveName){f[5] - '0', f[6] - 'A', f[7] - '0'};
    return 1;
}
static void name_make(char out[13], const SaveName* n) {
    snprintf(out, 13, "PE1_%c%c%c%c.SAV", region, '0' + n->style, 'A' + n->letter, '0' + n->gen);
}
// "bu10:BASLUS-00662000000" "0" "A" -> card 1, style 0, letter A
static int path_parse(const char* path, SaveName* n) {
    if (!DcCard_IsPath(path) || strlen(path) != 5 + 20)
        return -1;
    const int style = path[23] - '0', letter = path[24] - 'A';
    if (style < 0 || style > 9 || letter < 0 || letter >= SLOTS)
        return -1;
    region = path[7] == 'S' && path[8] == 'L' && path[9] == 'P' ? 'J' : 'U'; // BISLPS, BASLUS
    *n = (SaveName){style, letter, 0};
    return path[2] - '0';
}
int DcCard_IsPath(const char* p) {
    return p[0] == 'b' && p[1] == 'u' && (p[2] == '0' || p[2] == '1') && p[3] == '0' &&
           (p[4] == ':' || p[4] == '/');
}

// ===== Files =====
// The save inside a whole VMU file, or NULL if its CRC or sizes are wrong.
static const uint8_t* unpack(uint8_t* file, int blocks, int* size) {
    vmu_pkg_t pkg;
    const vmu_hdr_t* h = (const vmu_hdr_t*)file;
    if (blocks < 2 || h->icon_cnt != 1 || h->eyecatch_type || !h->data_len ||
        h->data_len > SAVE_BYTES || PKG_HEADER + h->data_len > (unsigned)blocks * BLOCK ||
        vmu_pkg_parse(file, blocks * BLOCK, &pkg) < 0)
        return NULL;
    *size = (int)h->data_len;
    return file + PKG_HEADER;
}

static int file_load(Card* c, maple_device_t* dev, int entry, uint8_t* out) {
    const vmu_dir_t* d = &c->dir[entry];
    if (!d->filesize || d->filesize > MAX_BLOCKS)
        return 0;
    vmufs_mutex_lock();
    int ok = vmufs_file_read(dev, c->fat, d, out) == 0;
    vmufs_mutex_unlock();
    return ok;
}

// Reads the card's directory and finds each slot's save.
static int card_list(Card* c, maple_device_t* dev) {
    c->listed = 0;
    vmufs_mutex_lock();
    int ok = vmufs_root_read(dev, &c->root) == 0 && formatted(&c->root) &&
             vmufs_dir_read(dev, &c->root, c->dir) == 0 && vmufs_fat_read(dev, &c->root, c->fat) == 0;
    vmufs_mutex_unlock();
    if (!ok)
        return 0;
    for (int i = 0; i < SLOTS; i++)
        c->slot[i] = -1;
    const int entries = c->root.dir_size * BLOCK / (int)sizeof(vmu_dir_t);
    for (int i = 0; i < entries; i++) {
        SaveName n, m;
        if (c->dir[i].filetype != VMU_FILE_DATA || !name_parse((char*)c->dir[i].filename, &n))
            continue;
        short* s = &c->slot[n.letter];
        if (*s >= 0) { // an interrupted save: the newer one, if it is whole
            name_parse((char*)c->dir[*s].filename, &m);
            const int newer = n.gen == (m.gen + 1) % 3 ? i : *s, older = newer == i ? *s : i;
            int size;
            *s = (short)(file_load(c, dev, newer, file_buf) &&
                                 unpack(file_buf, c->dir[newer].filesize, &size) ? newer : older);
        } else
            *s = (short)i;
    }
    c->listed = 1;
    return 1;
}

// ===== Directory, as the PS1 BIOS lists it =====
static int list_port, list_next;
static struct DIRENTRY* list_step(struct DIRENTRY* e) {
    Card* c = &cards[list_port];
    memset(e, 0, sizeof(*e));
    while (list_next < SLOTS) {
        SaveName n;
        int i = list_next++, at = c->slot[i];
        if (at < 0)
            continue;
        name_parse((char*)c->dir[at].filename, &n);
        char name[24];
        snprintf(name, sizeof(name), "%s000000%c%c", region == 'J' ? "BISLPS-01230" : "BASLUS-00662",
                 '0' + n.style, 'A' + n.letter);
        memcpy(e->name, name, 20);
        e->size = SAVE_BYTES;
        return e;
    }
    if (list_next++ > SLOTS)
        return NULL;
    // The game counts 15 blocks a card. What the VMU has no room for is listed
    // as somebody else's file, so those slots show as taken. One save's worth
    // stays free when it can: rewriting a save needs it.
    int saves = 0, room = vmufs_fat_free(&c->root, c->fat) / SAVE_BLOCKS;
    for (int i = 0; i < SLOTS; i++)
        saves += c->slot[i] >= 0;
    if (room && (saves || room > 1))
        room--;
    strcpy(e->name, "VMU");
    e->size = saves + room < SLOTS ? (SLOTS - saves - room) * SAVE_BYTES : 0;
    return e;
}

struct DIRENTRY* my_firstfile(char* path, struct DIRENTRY* first) {
    if (!DcCard_IsPath(path))
        return NULL;
    list_port = path[2] - '0';
    list_next = 0;
    maple_device_t* dev = device(list_port);
    return dev && card_list(&cards[list_port], dev) ? list_step(first) : NULL;
}

struct DIRENTRY* my_nextfile(struct DIRENTRY* e) { return e ? list_step(e) : NULL; }

// Never from the game: a VMU holds other games' saves. The game then says the
// format failed; the console's own menu can do it.
long my_format(char* fs) {
    (void)fs;
    return 0;
}

long my_erase(char* path) {
    (void)path;
    return 0;
}

// ===== Reading: one file at a time, as the game does =====
static struct {
    int port, entry, pos, loaded; // loaded: -1 failed, 1 data is the save
    uint8_t data[SAVE_BYTES];
} rd;

int DcCard_Open(const char* path) {
    SaveName n, m;
    int port = path_parse(path, &n);
    if (port < 0)
        return -1;
    maple_device_t* dev = device(port);
    Card* c = &cards[port];
    if (!dev || (!c->listed && !card_list(c, dev)) || c->slot[n.letter] < 0)
        return -1;
    name_parse((char*)c->dir[c->slot[n.letter]].filename, &m);
    if (m.style != n.style)
        return -1;
    rd.port = port;
    rd.entry = c->slot[n.letter];
    rd.pos = rd.loaded = 0;
    return DC_CARD_FD + port;
}

int DcCard_Seek(int fd, int offset) {
    if (fd != DC_CARD_FD + rd.port || offset < 0 || offset > SAVE_BYTES)
        return -1;
    return rd.pos = offset;
}

int DcCard_Read(int fd, void* buf, int n) {
    Card* c = &cards[rd.port];
    maple_device_t* dev = device(rd.port);
    if (fd != DC_CARD_FD + rd.port || !dev || !c->listed || n < 0 || rd.loaded < 0)
        return -1;
    if (!rd.loaded && rd.pos == PREVIEW_AT && n == PREVIEW_BYTES) {
        // the slot list: one block of the file, not all sixteen (17 ms each)
        const vmu_dir_t* d = &c->dir[rd.entry];
        const int at = PKG_HEADER + PREVIEW_AT;
        unsigned blk = d->firstblk < BLOCK / 2 ? c->fat[d->firstblk] : ~0u;
        _Static_assert((PKG_HEADER + PREVIEW_AT) / BLOCK == 1 &&
                           (PKG_HEADER + PREVIEW_AT) % BLOCK + PREVIEW_BYTES <= BLOCK, "one block");
        if (blk >= c->root.blk_cnt || vmu_block_read(dev, (uint16_t)blk, check_buf) != 0)
            return -1;
        memcpy(buf, check_buf + at % BLOCK, n);
        rd.pos += n;
        return n;
    }
    if (!rd.loaded) {
        int size;
        const uint8_t* save = file_load(c, dev, rd.entry, file_buf)
                                  ? unpack(file_buf, c->dir[rd.entry].filesize, &size) : NULL;
        if (!save) {
            rd.loaded = -1;
            return -1;
        }
        memset(rd.data, 0, sizeof(rd.data));
        memcpy(rd.data, save, size);
        rd.loaded = 1;
    }
    if (n > SAVE_BYTES - rd.pos)
        n = SAVE_BYTES - rd.pos;
    memcpy(buf, rd.data + rd.pos, n);
    rd.pos += n;
    return n;
}

void DcCard_Close(int fd) { (void)fd; }

// ===== Writing =====
// The PS1 file's own 16x16 icon, doubled. Its header: palette at 0x60, pixels
// at 0x80, two to a byte with the left one low; the VMU wants the left one high.
static void icon_make(const uint8_t* save, uint8_t icon[512], uint16_t pal[16]) {
    for (int i = 0; i < 16; i++) {
        unsigned p = save[0x60 + i * 2] | save[0x61 + i * 2] << 8;
        pal[i] = (uint16_t)(p ? 0xF000 | (p >> 1 & 15) << 8 | (p >> 6 & 15) << 4 | (p >> 11 & 15) : 0);
    }
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 16; x++) {
            unsigned two = save[0x80 + y / 2 * 8 + x / 2];
            icon[y * 16 + x] = (uint8_t)((x & 1 ? two >> 4 : two & 15) * 0x11);
        }
}

static int pack(const uint8_t* save, const SaveName* n, uint8_t* out) {
    uint8_t icon[512], *built = NULL;
    int len = SAVE_BYTES, size = 0;
    while (len > PREVIEW_AT + PREVIEW_BYTES && !save[len - 1])
        len--;
    vmu_pkg_t pkg = {.desc_short = "PARASITE EVE", .app_id = "PARASITE EVE", .icon_cnt = 1,
                     .icon_data = icon, .eyecatch_type = VMUPKG_EC_NONE, .data = save, .data_len = len};
    snprintf(pkg.desc_long, sizeof(pkg.desc_long), "Parasite Eve - slot %d", n->letter + 1);
    icon_make(save, icon, pkg.icon_pal);
    if (vmu_pkg_build(&pkg, &built, &size) < 0 || size > MAX_BLOCKS * BLOCK) {
        free(built);
        return 0;
    }
    memset(out, 0, MAX_BLOCKS * BLOCK);
    memcpy(out, built, size);
    free(built);
    return (size + BLOCK - 1) / BLOCK;
}

// The changed directory and FAT, once the caller has the mutex.
static int tables_write(Card* c, maple_device_t* dev) {
    return vmufs_fat_write(dev, &c->root, c->fat) == 0 && vmufs_dir_write(dev, &c->root, c->dir) == 0;
}

static int file_delete(Card* c, maple_device_t* dev, const char name[13]) {
    vmufs_mutex_lock();
    int ok = vmufs_file_delete(&c->root, c->fat, c->dir, name) == 0 && tables_write(c, dev);
    vmufs_mutex_unlock();
    if (!ok)
        c->listed = 0;
    return ok;
}

static int save(Card* c, maple_device_t* dev, SaveName n, const uint8_t* data) {
    if (!card_list(c, dev))
        return 0;
    char name[13], old[13] = "";
    const int entries = c->root.dir_size * BLOCK / (int)sizeof(vmu_dir_t);
    if (c->slot[n.letter] >= 0) {
        SaveName m;
        memcpy(old, c->dir[c->slot[n.letter]].filename, 12);
        name_parse(old, &m);
        n.gen = (m.gen + 1) % 3;
        for (int i = 0; i < entries; i++) { // what an interrupted save left
            char stale[13] = "";
            if (i == c->slot[n.letter] || c->dir[i].filetype != VMU_FILE_DATA ||
                !name_parse((char*)c->dir[i].filename, &m) || m.letter != n.letter)
                continue;
            memcpy(stale, c->dir[i].filename, 12);
            if (!file_delete(c, dev, stale))
                return 0;
        }
    }
    int blocks = pack(data, &n, file_buf);
    if (!blocks || vmufs_fat_free(&c->root, c->fat) < blocks) {
        printf("dc: card: no room, %d blocks needed\n", blocks);
        return 0;
    }
    name_make(name, &n);
    vmu_dir_t entry = {.filetype = VMU_FILE_DATA, .filesize = (uint16_t)blocks, .dirty = 1};
    memcpy(entry.filename, name, 12);
    vmufs_dir_fill_time(&entry);
    c->listed = 0;
    vmufs_mutex_lock();
    // blocks, then FAT, then directory: until the last, the card holds what it did
    int ok = vmufs_file_write(dev, &c->root, c->fat, c->dir, &entry, file_buf, blocks) == 0 &&
             tables_write(c, dev);
    vmufs_mutex_unlock();
    if (!ok)
        return 0;
    // Read everything back from the card, found by name as a load would.
    memcpy(check_buf, file_buf, sizeof(check_buf));
    if (!card_list(c, dev))
        return 0;
    int at = vmufs_dir_find(&c->root, c->dir, name);
    if (at < 0 || !file_load(c, dev, at, file_buf) || memcmp(file_buf, check_buf, blocks * BLOCK)) {
        if (at >= 0)
            file_delete(c, dev, name);
        c->listed = 0;
        return 0;
    }
    c->slot[n.letter] = (short)at;
    // Not deleted: the new one still wins, and the next save clears it.
    if (*old)
        file_delete(c, dev, old);
    return 1;
}

int Psyz_DcCardSave(const char* path, const void* data, int size) {
    SaveName n;
    int port = path_parse(path, &n);
    maple_device_t* dev = port >= 0 ? device(port) : NULL;
    if (!dev || size != SAVE_BYTES)
        return 0;
    uint64_t t0 = timer_us_gettime64();
    int ok = save(&cards[port], dev, n, data);
    printf("dc: card: slot %d %s in %u ms\n", n.letter + 1, ok ? "saved" : "NOT saved",
           (unsigned)((timer_us_gettime64() - t0) / 1000));
    return ok;
}
