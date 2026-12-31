/* The missions of Tenchu with either of its characters and the enemies, and the screens around it, moved by the game's own code,
 * through PsyZ (the PS1 SDK on KallistiOS).
 *   Dreamcast          PS1                what the game does with it
 *   stick              D-pad              run to where it points, from the camera, in proportion
 *   L, held                               guard: parries what comes from ahead, whatever the stick does
 *   R, held            L1                 the camera on the nearest enemy, until it is let go; then the stick back guards too.
 *                                         With no enemy to see, the stick looks around, and then the camera goes behind the player
 *   R, the stick, A    direction, twice   dash that way, any of them, once for each A
 *   R and A            down, twice        dash backwards, with the stick at rest
 *   R, down and A      down and cross     jump backwards
 *   X                  square             attack
 *   A                  cross              jump
 *   B                  circle             crouch; and a direction twice, roll
 *   Y                  triangle           use the item
 *   up                                    the camera goes behind the player, or behind the line to who is locked
 *   down               select             the map, while it is held
 *   left, right        L2, R2             choose the item
 *   Start              start              pause; there Start goes on, and Y with Start gives up
 *
 *   OPTIONS in the title: the stick can also be the D-pad of the PS1, which turns (WalkTank); and those of the game, see menu.c
 *   Start in a scene: skips it
 *   On the screens: A is the circle (yes), B the cross (no) and Start is start
 *   L+R with Start: invincible or not; it starts without it (WalkInvincible) */
#include <kos.h>
#include <dc/biosfont.h>
#include <dc/maple/keyboard.h>
#include <dc/maple/mouse.h>
#include <dc/maple/purupuru.h>
#include <dc/maple/vmu.h>
#include <dc/sd.h>
#include <dc/syscalls.h>
#include <ctype.h>
#include <dirent.h>
#include <fat/fs_fat.h>
#include <fcntl.h>
#include <setjmp.h>
#include <stddef.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "mad.h"
#include "motion.h"
#include "movie.h"
#include "adpcm.h"
#include "stage.h"
#include "walk.h"
#include <libetc.h>
#include <psyz/audio.h>

KOS_INIT_FLAGS(INIT_DEFAULT);

#define WIDTH 320
#define HEIGHT 240
#define SCREEN 320 /* distance of the projection */
#define OT_LENGTH 5000 /* depth / 4: that of the screens is the longest */
#define OT_STAGE 4773 /* up to STAGE_FAR, with what stage.c sends it behind */
#define MAX_PRIMITIVES 2000 /* PsyZ draws 2048 per frame, and the text needs some */
#define MAX_PEOPLE_PRIMITIVES 1200 /* so that there is always some floor */
#define MAX_OBJECT_PRIMITIVES 300
#define MAX_MENU_PRIMITIVES 1600 /* and of the two characters to choose from */
#define RADIUS 2000 /* of a character with its weapon */
#ifndef CHARACTER
#define CHARACTER -1 /* the one that is chosen; else 0 or 1, without the title the first time */
#endif
#ifndef START_PROCESS
#define START_PROCESS 0 /* 0x12 is the end of the game, as when the last mission is won */
#endif
#ifndef START_STAGE
#define START_STAGE 0 /* with it: StageID */
#endif
#ifndef LAYOUT
#define LAYOUT 0 /* any; else 1 to 3 */
#endif

typedef struct {
    DRAWENV draw;
    DISPENV disp;
    OT_TYPE ot[OT_LENGTH];
    void *packets;
} Frame;

/* PsyZ, dc_gpu.c */
void Psyz_DcDebugColor(float r, float g, float b);
/* dc_audio.c: it starts silent */
int Psyz_DcAudioToggle(void);
/* A frame of a movie, straight to the 24-bit screen that is in that part of the VRAM */
int Psyz_DcMovieFrame(const void *words, int x, int y, int w, int h);
/* The part of the map that L+R+up+Y measures */
void Psyz_DcSetRoom(int room);

static Frame frames[2];
static volatile unsigned blanks, alive; /* vblanks, and that of the last thing that went on, see Tell() */
enum { FONT_SIZE = BFONT_DREAMCAST_SPECIFIC };
static uint8_t font[FONT_SIZE]; /* ReadFont() */

extern const char *SystemOutSaid; /* motion.c */
static void Stop(const char *what) {
    printf("tenchu: %s\n", what);
    SystemOutSaid = what;
    abort();
}

static int steps; /* that the game has run, 30 per second */

/* Reading the disc takes a while, which the game does not have to make up for */
static void SkipTime(void) { steps = VSync(-1) / 2; }

/* Where a file is: that of the language, that of the voices, or else the one of all. `which`: 0 to PLACES - 1 */
enum { PLACES = 6 };
static const char *const folders_of_languages[] = {"es/", "en/", "ja/", "fr/", "it/", "pt/"}, *const names_of_voices[] = {"en", "ja", "fr", "it"};
static void Place(char *path, size_t size, const char *name, int which) {
    /* the other stages have in a folder the files that are not as in the first one, which are looked for before */
    char stage[12] = "";
    if (StageID && which < PLACES / 2)
        snprintf(stage, sizeof(stage), "stage%u/", (unsigned)(StageID + 1) % 100);
    which %= PLACES / 2;
    if (which == 1)
        snprintf(path, size, "/cd/voice/%s/%s%s", names_of_voices[WalkVoices], stage, name);
    else
        snprintf(path, size, "/cd/%s%s%s", which ? "" : folders_of_languages[WalkLanguage], stage, name);
}

/* As fs_load(), which can wait for ever (seen in Flycast, KOS 9cb0ce9e) when the bytes left after the last 32
 * are in the last 32 of a sector. Going back and forth ends the streaming, so those come by its cache */
static ssize_t ReadWhole(const char *path, void **data) {
    file_t file = fs_open(path, O_RDONLY);
    if (file == FILEHND_INVALID)
        return -1;
    ssize_t size = fs_total(file), first = size % 2048 > 2016 ? size & ~31 : size;
    *data = malloc(size);
    int good = *data && fs_read(file, *data, first) == first;
    if (good && first < size)
        good = fs_seek(file, 0, SEEK_SET) == 0 && fs_seek(file, first, SEEK_SET) == first &&
               fs_read(file, (char *)*data + first, size - first) == size - first;
    fs_close(file);
    if (good)
        return size;
    free(*data);
    *data = NULL;
    return -1;
}

static MotionFile Load(const char *name) {
    MotionFile file = {0};
    char path[64];
    int before = VSync(-1);
    (void)before;
    ssize_t size = -1;
    for (int which = 0; which < PLACES && size < 0; which++) {
        Place(path, sizeof(path), name, which);
        size = ReadWhole(path, &file.data);
    }
    if (size < 0)
        Stop(path);
    file.size = size;
    alive = blanks;
#ifdef TRACE
    printf("tenchu: %s, %d vblanks\n", name, VSync(-1) - before);
#endif
    SkipTime();
    return file;
}

/* The music and the voices. A thread reads them from the disc ahead of what is heard. The AICA could decode them by itself, but after any
 * silence or late buffer it went on from another value: up to half of the range was lost until the next song, and all that is heard clipped */
#define MUSIC_RATE 22050 /* as in tools/extract.py */
#define MUSIC_BUFFER 65536 /* of each side, in 16 bits: 1.5 s */
#define MUSIC_PART 16384 /* decoded at once, less than 1 ms */
#define RING (192 * 1024) /* 8 s of music */
#define CHUNK (32 * 1024) /* what is read at once */
#define AHEAD (2 * CHUNK) /* before it starts to be heard */
static snd_stream_hnd_t stream;
static mutex_t song_lock = MUTEX_INITIALIZER;
static uint8_t ring[RING] __attribute__((aligned(32)));
static struct {
    file_t file;
    size_t size, at; /* of the file */
    int repeats, playing, voice, volume, mono; /* these two, those that the stream has */
    volatile size_t filled, used; /* bytes, since it started */
    size_t quiet;                 /* and of silence, after them */
    volatile int whole;           /* there is no more to read */
    AdpcmSide sides[2];
} song = {.file = FILEHND_INVALID};

/* Returns 0 when there is nothing to do for now */
static int ReadSong(void) {
    mutex_lock_scoped(&song_lock);
    if (song.file == FILEHND_INVALID || song.whole || RING - (song.filled - song.used) < CHUNK)
        return 0;
    size_t to = song.filled % RING, size = CHUNK;
    if (size > RING - to)
        size = RING - to;
    if (size > song.size - song.at)
        size = song.size - song.at;
    if (fs_read(song.file, ring + to, size) != (ssize_t)size) {
        printf("tenchu: the disc does not give the music\n");
        song.whole = 1;
        return 0;
    }
    song.filled += size;
    song.at += size;
    if (song.at == song.size) {
        song.at = 0;
        song.whole = !song.repeats || fs_seek(song.file, 0, SEEK_SET) < 0;
    }
    return 1;
}

/* The movie, which the same thread reads ahead */
enum { FILM_BLOCKS = 12 }; /* 4 s */
static mutex_t film_lock = MUTEX_INITIALIZER;
static struct {
    file_t file;
    uint8_t *blocks;
    volatile unsigned filled, used;
    volatile int whole;
} film = {.file = FILEHND_INVALID};

static int ReadFilm(void) {
    mutex_lock_scoped(&film_lock);
    if (film.file == FILEHND_INVALID || film.whole || film.filled - film.used >= FILM_BLOCKS)
        return 0;
    if (fs_read(film.file, film.blocks + film.filled % FILM_BLOCKS * MOVIE_BLOCK, MOVIE_BLOCK) != MOVIE_BLOCK) {
        film.whole = 1;
        return 0;
    }
    film.filled++;
    return 1;
}

static void *Reader(void *unused) {
    for (;;)
        if (!ReadSong() && !ReadFilm())
            thd_sleep(50);
    return unused;
}

static void *MoreMusic(snd_stream_hnd_t from, int wanted, int *given) {
    static int16_t samples[MUSIC_BUFFER / 2] __attribute__((aligned(32))); /* half of the buffer of both sides */
    (void)from;
    if (wanted > (int)sizeof(samples))
        wanted = sizeof(samples);
    if (song.playing && wanted > MUSIC_PART) /* the first time it has to be all */
        wanted = MUSIC_PART;
    size_t from_ring = song.used % RING, left = song.filled - song.used;
    if (left > RING - from_ring)
        left = RING - from_ring;
    if (!left) { /* the end, or the disc is late */
        memset(samples, 0, wanted);
        *given = wanted;
        if (song.whole)
            song.quiet += wanted / 4;
        return samples;
    }
    if (left > (size_t)wanted / 4)
        left = wanted / 4;
    AdpcmDecode(song.sides, !song.voice, ring + from_ring, left, samples);
    song.used += left;
    *given = 4 * left;
    return samples;
}

/* As the options say, which can change while it is heard */
static void Mix(void) {
    int volume = 255 * MenuVolume(song.voice) / 127, mono = MenuMono();
    if (volume != song.volume)
        snd_stream_volume(stream, song.volume = volume);
    if (!song.voice && mono != song.mono)
        snd_stream_pan(stream, mono ? 128 : 0, mono ? 128 : 255);
    song.mono = mono;
}

static void Play(int id, int repeats) {
    char path[64];
    int stereo = id >= 100 && id < 200; /* the editor has voices from there on */

    if (song.playing)
        snd_stream_stop(stream);
    song.playing = 0;
    mutex_lock(&song_lock);
    if (song.file != FILEHND_INVALID)
        fs_close(song.file);
    song.file = FILEHND_INVALID;
    if (id >= 0) {
        char name[24];
        snprintf(name, sizeof(name), "%s/%d.adpcm", stereo ? "stereo" : "mono", id);
        for (int which = 0; which < PLACES && song.file == FILEHND_INVALID; which++) {
            Place(path, sizeof(path), name, which);
            song.file = fs_open(path, O_RDONLY);
        }
        if (song.file == FILEHND_INVALID)
            printf("tenchu: no music %d\n", id);
        else
            song.size = fs_total(song.file) & ~63; /* DMA in blocks of 32 bytes for each side */
        song.at = song.filled = song.used = song.quiet = song.whole = 0;
        song.repeats = repeats;
        song.sides[0] = song.sides[1] = (AdpcmSide){0, ADPCM_STEP};
    }
    mutex_unlock(&song_lock);
    if (song.file == FILEHND_INVALID)
        return;
    while (song.filled < AHEAD && ReadSong())
        ;
    SkipTime();
    if (!song.filled)
        return;
    song.voice = !stereo;
    snd_stream_start(stream, MUSIC_RATE, stereo);
    song.playing = 1;
    song.volume = -1, song.mono = 0; /* it starts in stereo */
    Mix();
    printf("tenchu: plays %d\n", id);
}

/* The end is not that of the file: the AICA still has a buffer of it */
static int Playing(void) {
    return song.playing && song.quiet < MUSIC_BUFFER / 4 ? (int)(song.used * 1000 / song.size) : -1;
}

/* The font of the console, copied when it starts. Its ROM is on the bus of the disc, and bfont_draw_ex() waits for as long as
 * the disc is being read: a scene froze when Reader() was in the middle of a voice longer than the ring, which only goes on if
 * this thread plays it, while this one was waiting to draw a subtitle */
static const uint8_t *rom;
static void ReadFont(void) {
    while (syscall_font_lock())
        thd_pass();
    rom = bfont_find_char('!') - BFONT_BYTES_PER_CHAR;
    memcpy(font, rom, FONT_SIZE);
    syscall_font_unlock();
}

static MotionFile latin; /* font.bin, see letters() of tools/languages.py */
static int Glyph(unsigned code, unsigned short *pixels) {
    enum { FIRST = 0x20, BYTES = 1 + WALK_GLYPH * WALK_GLYPH / 2 };
    if (code <= 0xFF) {
        const uint8_t *letter = (const uint8_t *)latin.data + (code < FIRST ? 0 : code - FIRST) * BYTES;
        for (int i = 0; i < WALK_GLYPH * WALK_GLYPH; i++) {
            int light = letter[1 + i / 2] >> i % 2 * 4 & 15;
            pixels[i] = light ? (1 + (light - 1) * 30 / 14) * 0x421 : 0; /* not even the edge is 0, which is not drawn */
        }
        return letter[0];
    }
    bfont_set_encoding(BFONT_CODE_SJIS);
    size_t at = bfont_find_char_jp(code) - rom;
    if (at > FONT_SIZE - BFONT_BYTES_PER_WIDE_CHAR)
        at = BFONT_WIDE_START; /* a space */
    for (int i = 0; i < WALK_GLYPH * WALK_GLYPH; i++)
        pixels[i] = font[at + i / 8] >> (7 - i % 8) & 1 ? 0x7FFF : 0;
    return WALK_GLYPH;
}

/* The high byte of a motion id: which Act* function of MOTION.C handles it */
static const char *Family(int id) {
    static const char *const names[] = {
        "NORMAL", "ACTION", "MOVE",  "SWIM",    "KAGI",     "ENGAGE", "CHASE", "ATTACK", "STATE",
        "JUMP",   "HANG",   "SQUAT", "STICKON", "CEILHANG", "SYURI",  "ITEM",  "DAMAGE", "DEAD"};
    unsigned family = (unsigned)id >> 8;
    return family < sizeof(names) / sizeof(names[0]) ? names[family] : "?";
}

/* For WalkInit(): the files are few, small and always needed */
static const WalkModel *OpenModel(const char *name) {
    enum { MODELS = 400 }; /* there are 280 on the disc, with those of the editor */
    static struct {
        char name[32];
        Mad mad;
        WalkModel model;
    } cache[MODELS];
    static int count;

    for (int i = 0; i < count; i++)
        if (!strcmp(cache[i].name, name))
            return &cache[i].model;
    if (count == MODELS || strlen(name) >= sizeof(cache[0].name))
        Stop("too many models");
    MotionFile file = Load(name);
    Mad *mad = &cache[count].mad;
    if (MadOpen(mad, file.data, file.size) < 0)
        Stop(name);
    strcpy(cache[count].name, name);
    cache[count].model = (WalkModel){mad->pieces, mad->parent, mad->offset, mad};
    return &cache[count++].model;
}

static const void *Still(int piece) {
    static const MATRIX still = {{{4096, 0, 0}, {0, 4096, 0}, {0, 0, 4096}}, {0, 0, 0}};
    (void)piece;
    return &still;
}

/* The memory card: files in the VMUs, each one in that where it is already or the first one with room for it. It takes a second or more, so
 * it is done apart. Those of the missions of the editor are not protected, so the console can copy them to the VMU of somebody else */
static struct {
    int operation, size;
    void *data;
    volatile int result;
    volatile unsigned since; /* the vblank when it started */
    volatile int alone;      /* the Jump Pack is still, and only the VMU is asked for anything */
} card;

/* The Jump Pack, if there is one. It is only told when that changes, and nothing while a VMU is used: they share the wires of the pad,
 * and with both the editor stopped as it saved a mission. CardWork() stops it before */
static void Rumble(int power) {
    static int now;
    if (card.result == WALK_CARD_BUSY) {
        now = 0;
        return;
    }
    int level = (power * 7 + 254) / 255; /* 0 to 7 */
    maple_device_t *device = level != now ? maple_enum_type(0, MAPLE_FUNC_PURUPURU) : NULL;
    purupuru_effect_t effect = {.motor = 1, .cont = level > 0, .fpow = level, .freq = level ? 26 : 0};
    if (device && purupuru_rumble(device, &effect) == MAPLE_EOK)
        now = level;
}

/* The pad of the PS1, by the table above. PsyZ gives L, R and Start as L1, R1 and start */
static int chord; /* Start is still held from something else, such as a screen */
static int pausing; /* and from opening the pause, where Y with it gives up */

static unsigned ReadPad(void) {
    enum { BOTH = PADL1 | PADR1 };
    unsigned dc = PadRead(0), pad;

    pad = dc & (PADRleft | PADRdown | PADRright | PADRup);
    if (dc & PADLup)
        pad |= WALK_CENTER;
    else if (dc & PADLdown)
        pad |= PADselect;
    else if (dc & PADLleft) /* not when the thumb rolls from the other two */
        pad |= PADL2;
    else if (dc & PADLright)
        pad |= PADR2;
    if ((dc & PADstart) && !chord) {
        chord = 1;
        if ((dc & BOTH) == BOTH) {
            WalkInvincible = !WalkInvincible;
            printf("tenchu: invincible %s\n", WalkInvincible ? "on" : "off");
        } else {
            pad |= PADstart;
            pausing = 1;
        }
    }
    if (!(dc & PADstart))
        chord = pausing = 0;

    maple_device_t *device = maple_enum_type(0, MAPLE_FUNC_CONTROLLER);
    const cont_state_t *state = device ? maple_dev_status(device) : NULL;
    if (state)
        pad |= WalkStick(state->joyx, state->joyy);
    else
        WalkStick(0, 0);
    return pad | (dc & PADL1 ? WALK_GUARD : 0) | (dc & PADR1 ? WALK_LOCK : 0);
}

/* In the editor, in its screens, a keyboard and a mouse are also the pad: as MenuPad() */
static volatile int mouse_x, mouse_y, mouse_wheel; /* what is left to do of what they have moved */
static unsigned typed; /* the vblank of the last Key() */
static unsigned Desk(void) {
    enum { MOVE = 24 /* counts for a square, 3 mm or so */, REST = 20 /* vblanks */ };
    static const struct { uint8_t key; unsigned pad; } keys[] = {
        {KBD_KEY_UP, PADLup}, {KBD_KEY_DOWN, PADLdown}, {KBD_KEY_LEFT, PADLleft}, {KBD_KEY_RIGHT, PADLright},
        {KBD_KEY_ENTER, PADRright}, {KBD_KEY_PAD_ENTER, PADRright}, {KBD_KEY_SPACE, PADRright},
        {KBD_KEY_BACKSPACE, PADRdown}, {KBD_KEY_DEL, PADRdown}, {KBD_KEY_R, PADRleft}, {KBD_KEY_V, PADRup},
        {KBD_KEY_Q, PADL1}, {KBD_KEY_PGUP, PADL1}, {KBD_KEY_E, PADR1}, {KBD_KEY_PGDOWN, PADR1}, {KBD_KEY_ESCAPE, PADstart}};
    static unsigned pulse, pad, frame;
    static int last_x, last_y, moved, typing;
    if (frame == alive) /* the screens can read it more than once for each frame */
        return pad | pulse;
    frame = alive;
    pad = 0;
    maple_device_t *device = maple_enum_type(0, MAPLE_FUNC_KEYBOARD);
    const kbd_state_t *board = device ? maple_dev_status(device) : NULL;
    if (board) {
        for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++)
            if (board->key_states[keys[i].key].is_down)
                pad |= keys[i].pad;
        if (blanks - typed < 10)
            typing = 1;
        else if (!pad) /* and the one that ended it does nothing else until it is released */
            typing = 0;
        if (typing)
            pad = 0;
        else
            while (kbd_queue_pop(device, true) != KBD_QUEUE_END) /* that is not to be typed later */
                ;
    }

    device = maple_enum_type(0, MAPLE_FUNC_MOUSE);
    const mouse_state_t *mouse = device ? maple_dev_status(device) : NULL;
    if (!mouse)
        return pulse = 0, pad;
    if (mouse->buttons & MOUSE_LEFTBUTTON)
        pad |= PADRright;
    if (mouse->buttons & MOUSE_RIGHTBUTTON)
        pad |= PADRdown;
    if (mouse->buttons & (MOUSE_MIDDLEBUTTON | MOUSE_SIDEBUTTON))
        pad |= PADstart;
    irq_disable_scoped();
    if (mouse_x != last_x || mouse_y != last_y)
        moved = blanks;
    else if (blanks - moved > REST) /* a hand that trembles goes nowhere */
        mouse_x = mouse_y = 0;
    if (pulse) /* released between one square and the next one */
        pulse = 0;
    else if (mouse_wheel) {
        pulse = mouse_wheel < 0 ? PADL1 : PADR1;
        mouse_wheel = 0;
    } else {
        volatile int *way = abs(mouse_x) >= abs(mouse_y) ? &mouse_x : &mouse_y;
        if (abs(*way) >= MOVE) {
            pulse = way == &mouse_x ? *way < 0 ? PADLleft : PADLright : *way < 0 ? PADLup : PADLdown;
            *way -= *way < 0 ? -MOVE : MOVE;
            if (abs(*way) > 4 * MOVE) /* it does not go on for long after the hand */
                *way = *way < 0 ? -4 * MOVE : 4 * MOVE;
        }
    }
    last_x = mouse_x, last_y = mouse_y;
    return pad | pulse;
}

static int Key(void) {
    maple_device_t *device = maple_enum_type(0, MAPLE_FUNC_KEYBOARD);
    typed = blanks;
    if (!device || !maple_dev_status(device))
        return 0;
    int all = kbd_queue_pop(device, false), key = all & 0xFF;
    if (all == KBD_QUEUE_END)
        return 0;
    if (key == KBD_KEY_LEFT || key == KBD_KEY_RIGHT)
        return key == KBD_KEY_LEFT ? WALK_KEY_LEFT : WALK_KEY_RIGHT;
    return (unsigned char)kbd_key_to_ascii(key, kbd_get_state(device)->region, (kbd_mods_t){.raw = all >> 8 & 0xFF}, (kbd_leds_t){.raw = all >> 16 & 0xFF});
}

/* That of the screens and the pause */
static unsigned MenuPad(void) {
    unsigned dc = PadRead(0), pad = dc & (PADstart | PADLup | PADLdown | PADLleft | PADLright | PADL1 | PADR1 | PADRleft);

    if (!(dc & PADstart))
        pausing = 0;
    if (pausing)
        pad &= ~PADstart;
    if (dc & PADRdown)
        pad |= PADRright;
    if (dc & PADRright)
        pad |= PADRdown;
    if (dc & PADRup) /* Y is triangle, for the codes, and with Start it is select, to leave */
        pad |= dc & PADstart ? PADselect : PADRup;
    if (!(pad & (PADLup | PADLdown | PADLleft | PADLright))) {
        maple_device_t *device = maple_enum_type(0, MAPLE_FUNC_CONTROLLER);
        const cont_state_t *state = device ? maple_dev_status(device) : NULL;
        if (state)
            pad |= WalkStick(state->joyx, state->joyy);
        WalkStick(0, 0);
    }
    return WalkTrial ? pad | Desk() : pad;
}

/* These return the primitives sent */
static int DrawCharacters(MATRIX *view, const int eye[3], Frame *frame, int *people) {
    enum { PEOPLE = 64 };
    const WalkModel *character;
    unsigned hidden;
    int drawn = 0, count = 0, order[PEOPLE], away[PEOPLE];

    *people = 0;
    /* The player, and then the nearest ones: when they do not all fit, it is the ones that are hardly seen that are missing */
    for (int n = 0; n < PEOPLE && WalkCharacter(n, &hidden); n++, count++) {
        const MATRIX *stand = WalkMatrix(-1);
        int far = n ? abs(stand->t[0] - eye[0]) + abs(stand->t[2] - eye[2]) : -1, i = n;
        for (; i > 0 && away[i - 1] > far; i--)
            order[i] = order[i - 1], away[i] = away[i - 1];
        order[i] = n, away[i] = far;
    }
    for (int n = 0; n < count && (character = WalkCharacter(order[n], &hidden)); n++) {
        MATRIX stand = *(const MATRIX *)WalkMatrix(-1), body, held[2];
        const WalkModel *weapon[2];
        int need = ((const Mad *)character->model)->primitives;

        for (int i = 0; i < 3; i++)
            stand.t[i] -= eye[i];
        CompMatrix(view, &stand, &body);
        /* out of the screen, for something that fits in a sphere of that radius */
        if (body.t[2] < -RADIUS || body.t[2] > STAGE_FAR || abs(body.t[0]) > body.t[2] / 2 + RADIUS)
            continue;
        /* and those of the weapons, with the matrices of the pieces that hold them, which the next
         * MadDraw() replaces */
        for (int i = 0; i < 2; i++) {
            int piece;
            const void *matrix;
            if ((weapon[i] = WalkWeapon(i, &piece, &matrix)))
                need += ((const Mad *)weapon[i]->model)->primitives;
        }
        if (drawn + need > MAX_PEOPLE_PRIMITIVES)
            continue;
        void *packets = (char *)frame->packets + drawn * MAD_PACKET_BYTES;
        int level, floor[4] = {view->m[0][1], view->m[1][1], view->m[2][1]}, ground[4] = {floor[0], floor[1], floor[2], stand.t[1]};
        MadGround = ground;
        /* The head and the arms of the player go into the walls, jumping or fighting against them. It is as in the PS1, which
         * draws all the scenery that much behind; for the enemies it would show them through the walls */
        if (order[n] == 0)
            MadNearer = 880;
        if (WalkWater(&level)) {
            floor[3] = level - eye[1];
            MadFloor = floor;
        }
        drawn += MadDraw(character->model, &body, WalkMatrix, hidden, frame->ot, OT_LENGTH, packets);
        for (int i = 0; i < 2; i++) {
            int piece;
            const void *matrix;
            if (WalkWeapon(i, &piece, &matrix)) {
                MATRIX on = *MadWorld(piece), own = *(const MATRIX *)matrix;
                CompMatrix(&on, &own, &held[i]);
            }
        }
        for (int i = 0; i < 2; i++)
            if (weapon[i])
                drawn += MadDraw(weapon[i]->model, &held[i], Still, 0, frame->ot, OT_LENGTH,
                                 (char *)frame->packets + drawn * MAD_PACKET_BYTES);
        MadFloor = MadGround = NULL;
        MadNearer = MAD_NEARER;
        ++*people;
    }
    return drawn;
}

/* The shadows and items, and the effects and the life bar, which are primitives already */
static int DrawRest(Frame *frame, int drawn) {
    const void *matrix;
    const WalkModel *object;
    unsigned hidden;
    int before = drawn, count, most = WalkMenu ? MAX_MENU_PRIMITIVES : MAX_OBJECT_PRIMITIVES;

    for (int n = 0; (object = WalkObject(n, &matrix, &hidden)); n++) {
        MATRIX at = *(const MATRIX *)matrix;
        if (drawn - before + ((const Mad *)object->model)->primitives <= most)
            drawn += MadDraw(object->model, &at, Still, hidden, frame->ot, OT_LENGTH,
                             (char *)frame->packets + drawn * MAD_PACKET_BYTES);
    }
    const WalkPacket *packet = WalkPackets(&count);
    for (; count--; packet++) {
        if (packet->depth >= (WalkMenu ? OT_LENGTH : OT_STAGE))
            continue; /* farther than the stage */
        char *out = (char *)frame->packets + drawn++ * MAD_PACKET_BYTES;
        /* those of the screen itself are at 8 or less. With the others only their middle is known, and some lie on the floor or a wall */
        int far = WalkMenu || packet->depth <= 16 ? 0 : packet->depth * 4 > 200 + 100 ? packet->depth * 4 - 200 : 100;
        unsigned *words = (unsigned *)(out + sizeof(OT_TYPE));
        if (far) {
            *words++ = MAD_DEPTH(0);
            *words++ = far | far << 16;
            *words++ = far | far << 16;
        }
        setlen(out, packet->length + (far ? MAD_DEPTH_WORDS : 0));
        memcpy(words, packet->words, packet->length * 4);
        AddPrim(&frame->ot[packet->depth], out);
        if (packet->blend >= 0) {
            out = (char *)frame->packets + drawn++ * MAD_PACKET_BYTES;
            setDrawTPage(out, 0, 1, packet->blend << 5);
            AddPrim(&frame->ot[packet->depth], out);
        }
    }
    return drawn - before;
}

/* What MenuCaption() has for that frame, over the buffer of the movie at `y` */
static void Caption(const MotionFile *lines, int number, int y) {
    Frame *frame = &frames[0];
    DRAWENV draw;
    if (!lines->data)
        return;
    MenuCaption(lines, number);
    ClearOTagR(frame->ot, OT_LENGTH);
    DrawRest(frame, 0);
    SetDefDrawEnv(&draw, 0, y, WIDTH, HEIGHT);
    PutDrawEnv(&draw);
    DrawOTag(&frame->ot[OT_LENGTH - 1]);
}

/* A movie, which any button that accepts ends. Without its files, or the memory, there is none */
static void Movie(int which) {
    static const struct {
        const char *name;
        int sound; /* from 100 on, music; else a voice */
        int lines, whole; /* it has subtitles; it cannot be skipped */
    } movies[] = {[WALK_LOGO] = {"acquire", 122, 0, 0}, [WALK_OPENING] = {"open", 120, 0, 0}, [WALK_TRAINING] = {"training", 91, 1, 0},
                  [WALK_END_RIKIMARU] = {"endriki", 140, 1, 1}, [WALK_END_AYAME] = {"endaya", 141, 1, 1}, [WALK_CREDITS] = {"credits", 142, 0, 0}};
    enum { BLANKS = 4 /* per frame */, LATE = 2 /* frames, and then they are not decoded */ };
    static DISPENV shown[2];
    MotionFile lines = {0};
    char path[32];
    uint16_t *words = malloc(MOVIE_WORDS * sizeof(*words));
    unsigned last = ~0u;
    size_t at = 0, size;
    int number = 0, seen = 0, start;

    WalkMenu = 1; /* for DrawRest() */
    if (movies[which].lines) {
        snprintf(path, sizeof(path), "%s/%s.txt", movies[which].name, names_of_voices[WalkVoices]);
        lines = Load(path);
    }
    snprintf(path, sizeof(path), "/cd/%s.mov", movies[which].name);
    film.blocks = memalign(32, FILM_BLOCKS * MOVIE_BLOCK);
    film.filled = film.used = film.whole = 0;
    if (words && film.blocks)
        film.file = fs_open(path, O_RDONLY);
    while (film.filled < FILM_BLOCKS / 2 && ReadFilm())
        ;
    if (film.filled) {
        SetDispMask(0);
        for (int i = 0; i < 2; i++) {
            SetDefDispEnv(&shown[i], 0, i * HEIGHT, WIDTH, HEIGHT);
            shown[i].isrgb24 = 1;
            PutDispEnv(&shown[i]);
        }
        Play(movies[which].sound, 0);
        start = VSync(-1);
        for (;;) {
            unsigned pad = PadRead(0);
            if (!movies[which].whole && (pad & ~last & (PADstart | PADRdown)))
                break;
            last = pad;
            if (song.playing)
                Mix(), snd_stream_poll(stream);
            if (film.used == film.filled) {
                if (film.whole)
                    break;
                thd_sleep(5);
                continue;
            }
            const uint8_t *frame = MovieNext(film.blocks + film.used % FILM_BLOCKS * MOVIE_BLOCK, &at, &size);
            if (!frame) {
                at = 0;
                film.used++;
                continue;
            }
            int due = start + number++ * BLANKS;
            if (VSync(-1) > due + LATE * BLANKS || MovieFrame(frame, size, words) < 0 ||
                !Psyz_DcMovieFrame(words, 0, shown[seen & 1].disp.y, WIDTH, HEIGHT))
                continue;
            if (VSync(-1) < due) {
                if (seen) /* the decoder has dropped it from the frame that is still seen */
                    Caption(&lines, number - 2, shown[(seen - 1) & 1].disp.y);
                do
                    VSync(0);
                while (VSync(-1) < due);
            }
            Caption(&lines, number - 1, shown[seen & 1].disp.y);
            PutDispEnv(&shown[seen++ & 1]);
            VSync(0);
            SetDispMask(1);
        }
        printf("tenchu: movie %s, %d frames shown of %d, in %d vblanks\n", movies[which].name, seen, number, VSync(-1) - start);
        Play(-1, 0);
        PutDispEnv(&frames[0].disp);
        SetDispMask(1);
    }
    mutex_lock(&film_lock);
    alive = blanks;
    if (film.file != FILEHND_INVALID)
        fs_close(film.file);
    film.file = FILEHND_INVALID;
    mutex_unlock(&film_lock);
    free(film.blocks);
    free(words);
    free(lines.data);
    SkipTime();
}

/* What the VMU shows while it is written, in any language: the star of the icon of the file, and "saving" in Japanese */
static const uint8_t saving[WALK_LCD_BYTES] = {
    0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x03, 0x80, 0x00, 0x00, 0x00, 0x00, 0x03, 0x80, 0x00, 0x00, 0x00, 0x00, 0x0E, 0xE0, 0x00, 0x00, 0x19, 0x98, 0xFC, 0x7E, 0x33, 0x30,
    0x19, 0x98, 0x0E, 0xE0, 0x33, 0x30, 0x00, 0x00, 0x03, 0x80, 0x00, 0x00, 0x00, 0x00, 0x03, 0x80, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x13, 0xF8, 0x04, 0x00, 0x01, 0x00, 0x12, 0x08, 0x04, 0x00, 0x01, 0x00, 0x22, 0x08, 0xFF, 0xF8, 0x01, 0x00,
    0x22, 0x08, 0x08, 0x00, 0x7F, 0xFC, 0x63, 0xF8, 0x0B, 0xF8, 0x41, 0x04, 0x60, 0x40, 0x10, 0x10, 0x41, 0x04, 0xA0, 0x40, 0x30, 0x20, 0x41, 0x04,
    0x2F, 0xFC, 0x50, 0x40, 0x41, 0x04, 0x20, 0xE0, 0x97, 0xFC, 0x7F, 0xFC, 0x21, 0x50, 0x10, 0x40, 0x01, 0x00, 0x22, 0x48, 0x10, 0x40, 0x01, 0x00,
    0x24, 0x44, 0x10, 0x40, 0x01, 0x00, 0x28, 0x42, 0x10, 0x40, 0x01, 0x00, 0x20, 0x40, 0x11, 0x40, 0x01, 0x00, 0x20, 0x40, 0x10, 0x80, 0x01, 0x00};
static int saving_until, radar_next; /* vblanks */

/* What is around the player, on the screen of each VMU, some times per second */
static void Radar(void) {
    static uint8_t last[WALK_LCD_BYTES] __attribute__((aligned(4)));
    static int sent = -1;
    uint8_t lcd[WALK_LCD_BYTES] __attribute__((aligned(4))) = {0};
    int now = VSync(-1);

    if (!WalkMenu)
        WalkRadar(now < radar_next ? NULL : lcd);
    if (now < radar_next)
        return;
    radar_next = now + 10;
    if (now < saving_until)
        memcpy(lcd, saving, sizeof(lcd));
    if (sent == 0 && !memcmp(lcd, last, sizeof(lcd)))
        return;
    memcpy(last, lcd, sizeof(lcd));
    sent = 0; /* else again the next time: one of them was busy */
    maple_device_t *vmu;
    for (int i = 0; (vmu = maple_enum_type(i, MAPLE_FUNC_LCD)); i++)
        sent |= vmu_draw_lcd_rotated(vmu, lcd);
}

/* Those of the two frames */
static void Screens(int width) {
    for (int i = 0; i < 2; i++) {
        SetDefDrawEnv(&frames[i].draw, 0, i * HEIGHT, width, HEIGHT);
        SetDefDispEnv(&frames[i].disp, 0, (1 - i) * HEIGHT, width, HEIGHT);
        frames[i].draw.isbg = 1;
        setRGB0(&frames[i].draw, 0, 0, 0); /* the colour of the fog */
    }
}

static Stage stage;
static WalkProp moving[64]; /* what the editor has over its map */
static int moving_count;
static void Draw(void) {
    static unsigned n;
    Frame *frame = &frames[n & 1];
    alive = blanks;
    int eye[3], lost = 0, people = 0, drawn = 0, around = 0;

    if (song.playing)
        Mix(), snd_stream_poll(stream);
    Radar();
    ClearOTagR(frame->ot, OT_LENGTH);
    if (frame->draw.clip.w != (WalkMenu && WalkWide ? WalkWide : WIDTH))
        Screens(WalkMenu && WalkWide ? WalkWide : WIDTH);
    if (WalkMenu)
        DrawRest(frame, 0);
    else {
        MATRIX view = *(const MATRIX *)WalkCamera(eye);
        const int *feet = WalkPosition();
        /* squares of 16000: tens along x, units along z, from 1 */
        if (feet)
            Psyz_DcSetRoom(10 * ((feet[0] + 64000) / 16000 + 1) + (feet[2] + 64000) / 16000 + 1);
        drawn = DrawCharacters(&view, eye, frame, &people);
        drawn += DrawRest(frame, drawn);
        for (int i = 0; i < moving_count; i++)
            StageMove(&stage, i, moving[i].place[0], moving[i].place[1], moving[i].place[2]);
        around = StageDraw(&stage, &view, eye, SCREEN, frame->ot, OT_STAGE,
                           (char *)frame->packets + drawn * MAD_PACKET_BYTES, drawn < MAX_PRIMITIVES ? MAX_PRIMITIVES - drawn : 0, &lost);
    }
    PutDispEnv(&frame->disp);
    PutDrawEnv(&frame->draw);
    DrawOTag(&frame->ot[OT_LENGTH - 1]);
    VSync(0); /* shows it */
#ifdef TRACE
    if (n % 30 == 0 && WalkMenu)
        printf("tenchu: frame %u at vblank %d, on a screen\n", n, VSync(-1));
    else if (n % 30 == 0 && WalkPosition()) {
        const int *feet = WalkPosition();
        printf("tenchu: frame %u at vblank %d, %d people, %d + %d primitives, %d lost, life %d, locked %d, %s %03x at %d %d %d\n", n,
               VSync(-1), people, drawn, around, lost, WalkLife(), WalkLocked(), Family(WalkMotion()), WalkMotion(), feet[0], feet[1],
               feet[2]);
    }
#else
    (void)lost, (void)people, (void)around;
#endif
    n++;
}

/* Until the game has to run again. Nothing changes in between, so drawing it twice would only take
 * away the time that a heavier frame needs */
static void Wait(void) {
    while (VSync(-1) / 2 <= steps)
        VSync(0);
}

/* During the scenes, the screens and the pause, in which WalkStep() does not return. When they are late, for the voices, not
 * all the frames are seen */
static void SceneFrame(void) {
    static int unseen;
    static unsigned last;
    unsigned pad = PadRead(0);
    if (WalkPlaying) /* WalkStep() has just been called, from trial.c */
        Rumble(WalkRumble());
    else {
        if ((pad & ~last & PADstart) && !(pad & (PADL1 | PADR1)))
            WalkSkipScene();
        Rumble(0);
        chord |= (pad & PADstart) != 0;
    }
    last = pad;
    if (++steps <= VSync(-1) / 2 && ++unseen < 4)
        return;
    unseen = 0;
    Draw();
    while (VSync(-1) / 2 < steps)
        VSync(0);
}

static MotionFile packs[6]; /* of textures: the one that is number PLAYER is of the character */
enum { PLAYER = 2, PACKS = sizeof(packs) / sizeof(packs[0]) };

static void Textures(void) {
    for (int i = 0; i < PACKS; i++)
        if (TpdUpload(packs[i].data, packs[i].size) < 0)
            Stop("bad textures");
}

extern void *sbrk(ptrdiff_t more); /* newlib only gives it without strict C */

static MotionFile tables;

static MotionFile map, objects, con, events;
static int of_stage = -1;
/* What is only of the stage that there is. free() before the others are read, so that the largest ones fit in the same place */
static void Unload(void) {
    MotionFile *stale[] = {&map, &objects, &con, &events, &packs[0], &packs[4], &packs[5]};
    for (size_t i = 0; i < sizeof(stale) / sizeof(stale[0]); i++) {
        free(stale[i]->data);
        stale[i]->data = NULL;
    }
    free(stage.pieces);
    stage.pieces = NULL;
    stage.count = moving_count = 0;
    of_stage = -1;
}

/* For the editor, see WalkSystem.stage */
static void BuildStage(const MotionFile *built, const WalkProp *props, int count) {
    StageProp placed[sizeof(moving) / sizeof(moving[0])];
    Unload();
    if (!built)
        return;
    map = *built;
    for (int i = 0; i < count; i++) {
        moving[i] = props[i];
        placed[i] = (StageProp){props[i].model->model, props[i].place[0], props[i].place[1], props[i].place[2], props[i].turn};
    }
    if (StageBuild(&stage, map.data, map.size, placed, count) < 0)
        Stop("bad map of the editor");
    moving_count = count;
}

/* Everything of the stage and of that character, on another layout of the enemies. Returns the layout */
static int LoadStage(int character) {
    static const char *const folders[] = {"RIKIMARU", "AYAME"};
    static MotionFile old[6];
    static int language = -1;
    char name[32], layout[] = "layout1";
    /* The game also chooses one of the three layouts of the enemies */
    int number = LAYOUT ? LAYOUT : WalkLayout ? WalkLayout : 1 + rand() % 3;

    if (of_stage != StageID) {
        Unload();
        of_stage = StageID;
        map = Load("map.mad");
        objects = Load("objects.mad");
        con = Load("stage.con");
        events = Load("stage.esd");
        packs[0] = Load("stage.tpd");
        packs[4] = Load("scroll.tpd");
        packs[5] = Load("chart.tpd");
        if (StageOpen(&stage, map.data, map.size, objects.data, objects.size, con.data, con.size) < 0)
            Stop("bad stage");
    }
    if (!packs[1].data)
        packs[1] = Load("common.tpd");
    if (language != WalkLanguage) {
        free(packs[3].data);
        packs[3] = Load("images.tpd");
        language = WalkLanguage;
    }
    free(packs[PLAYER].data);
    snprintf(name, sizeof(name), "%s/model.tpd", folders[character]);
    packs[PLAYER] = Load(name);
    Textures();

    /* The game changes these, so they are read each time */
    layout[sizeof(layout) - 2] = '0' + number;
    snprintf(name, sizeof(name), "%s/model.amd", folders[character]);
    MotionFile files[] = {Load("common.amd"), Load(name), Load("stage.amd"), Load("stage.acm"), Load(layout), StageID == WALK_SHIP ? Load("boss.acm") : (MotionFile){0}};
    snprintf(name, sizeof(name), "%s/%s.cad", folders[character], names_of_voices[WalkVoices]);
    WalkFiles walk = {
        .area = files[3],
        .boss = files[5],
        .tables = tables,
        .layout = files[4],
        .images = packs[3],
        .character = character,
        .events = events,
        .scenes = Load(name), /* the game frees it */
        .construction = con,
        .scrolls = packs[4],
        .chart = packs[5],
    };
    if (MotionLoad(&files[0], &files[1], &files[2]) < 0)
        Stop("bad motions");
    if (WalkInit(&walk) < 0)
        Stop("bad area map or layout");
    for (int i = 0; i < 6; i++) {
        free(old[i].data);
        old[i] = files[i];
    }
    snprintf(name, sizeof(name), "%s/sounds.vab", folders[character]);
    MotionFile sounds = Load(name);
    if (WalkSound(&sounds) < 0)
        Stop("bad sounds");
    printf("tenchu: %s, layout %d, stage %d, %d pieces, %d primitives in the map, %lu bytes free\n", folders[character],
           number, 1 + (int)StageID, stage.count, stage.map.primitives, (unsigned long)(_arch_mem_top - (uint32_t)sbrk(0)) + mallinfo().fordblks);
    return number - 1;
}

/* When the program ends by itself, or nothing new is seen for a while, it tells why over the image that stays: else only that is seen,
 * and there is no other way to know what happened in a console. Straight to the screen, as nothing else may work */
static kthread_t *game;
static int lost_pads; /* times, see WatchPads() */

static void Tell(const char *what, uint32_t pc, uint32_t from) {
    enum { LINES = 5, WIDE = 640, LEFT = 40, TOP = 60 };
    char text[LINES][48];
    const uint8_t *letters = font + BFONT_BYTES_PER_CHAR; /* from '!' */
    snprintf(text[0], sizeof(text[0]), "STOP %s", what ? what : "");
    snprintf(text[1], sizeof(text[1]), "PC %08lX PR %08lX", (unsigned long)pc, (unsigned long)from);
    snprintf(text[2], sizeof(text[2]), "GAME %08lX %08lX %d %s", (unsigned long)CONTEXT_PC(game->context), (unsigned long)game->context.pr, game->state,
             game->state != STATE_READY && game->state != STATE_RUNNING && game->wait_msg ? game->wait_msg : "");
    snprintf(text[3], sizeof(text[3]), "CARD %d %d PADS %d %d %d", card.operation, card.result, maple_state.dma_in_progress, maple_state.dma_cntr, lost_pads);
    snprintf(text[4], sizeof(text[4]), "MEMORY %lu", (unsigned long)(_arch_mem_top - (uint32_t)sbrk(0)));
    for (int line = 0; line < LINES; line++)
        dbgio_printf("tenchu: %s\n", text[line]);
    for (int line = 0; line < LINES; line++)
        for (int n = 0; text[line][n]; n++)
            for (int y = 0; y < BFONT_HEIGHT; y++)
                for (int x = 0; x < BFONT_THIN_WIDTH; x++) {
                    int bit = y * BFONT_THIN_WIDTH + x;
                    unsigned char c = text[line][n];
                    int ink = c > ' ' && c < 127 && letters[(c - '!') * BFONT_BYTES_PER_CHAR + bit / 8] >> (7 - bit % 8) & 1;
                    vram_s[(PVR_GET(PVR_FB_ADDR) & 0x7FFFFF) / 2 + (TOP + line * BFONT_HEIGHT + y) * WIDE + LEFT + n * BFONT_THIN_WIDTH + x] = ink ? 0xFFFF : 0x001F;
                }
}

void __wrap_abort(void) {
    irq_disable();
    Tell(SystemOutSaid, (uint32_t)__builtin_return_address(0), 0);
    for (;;)
        ;
}
static void BadAssert(const char *file, int line, const char *what, const char *why, const char *function) {
    char text[48];
    (void)why, (void)file;
    snprintf(text, sizeof(text), "%s:%d %s", function, line, what);
    irq_disable();
    Tell(text, (uint32_t)__builtin_return_address(0), 0);
    for (;;)
        ;
}
static void Crash(irq_t code, irq_context_t *at, void *unused) {
    char text[16];
    (void)unused;
    snprintf(text, sizeof(text), "EXCEPTION %03X", (unsigned)code);
    Tell(text, at->pc, at->pr);
    for (;;)
        ;
}

/* Connecting something to a pad can lose what the console was asking to it. KOS 9cb0ce9e does not get over that: the pads stop for ever,
 * or a request to the VMU that was given up is still in the queue, and the next one stops the program (assert) */
extern void __real_maple_frame_init(maple_frame_t *frame);
void __wrap_maple_frame_init(maple_frame_t *frame) {
    irq_disable_scoped();
    maple_queue_remove(frame); /* if it is there */
    frame->state = MAPLE_FRAME_UNSENT; /* what was there can have been sent since it was locked */
    __real_maple_frame_init(frame);
}

/* While a VMU is used, nothing else goes through those wires: neither the buttons nor what is connected. KOS takes the VMU for unplugged, and
 * frees what it has of it, as soon as the pad does not tell of it once, which can be while it writes, and with a Jump Pack next to it the
 * editor stopped. The buttons stay as they were until it is over, a second or two */
extern void __real_maple_vbl_irq_hnd(uint32_t code, void *state);
void __wrap_maple_vbl_irq_hnd(uint32_t code, void *state) {
    if (card.result != WALK_CARD_BUSY || !card.alone)
        __real_maple_vbl_irq_hnd(code, state);
    else if (!maple_state.dma_in_progress)
        maple_queue_flush();
}

/* Nor does it stop waiting for the last request to a VMU, which can never end: the mission editor stopped there, before its list */
int __wrap_maple_frame_lock(maple_frame_t *frame) {
    enum { TRIES = 100 /* of 10 ms: writing a block takes less */ };
    for (int i = 0; maple_frame_trylock(frame) < 0; i++) {
        thd_sleep(10);
        if (i < TRIES)
            continue;
        maple_queue_remove(frame);
        frame->state = MAPLE_FRAME_VACANT;
    }
    return 0;
}

/* Each block that does not answer takes from 0.1 to 1 s, and a file has many. After some time with failures all the others fail at once: the
 * game says that it could not, and asks whether to try again, instead of looking as if it had stopped */
static int failures;
static int Late(void) {
    enum { PATIENCE = 480 /* vblanks */ };
    return failures && blanks - card.since > PATIENCE;
}
extern int __real_vmu_block_read(maple_device_t *vmu, uint16_t block, uint8_t *to), __real_vmu_block_write(maple_device_t *vmu, uint16_t block, const uint8_t *from);
int __wrap_vmu_block_read(maple_device_t *vmu, uint16_t block, uint8_t *to) {
    int result = MAPLE_ETIMEOUT;
    for (int i = 0; i < 4 && result != MAPLE_EOK && !Late(); i++) { /* as many as KOS does to write */
        if (i)
            thd_sleep(50);
        result = __real_vmu_block_read(vmu, block, to);
        failures += result != MAPLE_EOK;
    }
    return result;
}
int __wrap_vmu_block_write(maple_device_t *vmu, uint16_t block, const uint8_t *from) {
    int result = Late() ? MAPLE_ETIMEOUT : __real_vmu_block_write(vmu, block, from);
    failures += result != MAPLE_EOK;
    return result;
}

/* Each vblank: a transfer takes one or two. Ending it as if it were done, all that was asked has no answer, and it is asked again */
static void WatchPads(uint32_t code, void *unused) {
    enum { STUCK = 600, /* the disc can take some seconds */ LOST = 5 /* vblanks, less than the 100 ms that the VMU is waited for */ };
    static int done, late;
    (void)code, (void)unused;
    maple_device_t *device = maple_enum_type(0, MAPLE_FUNC_MOUSE);
    const mouse_state_t *mouse = device ? maple_dev_status(device) : NULL;
    if (mouse) /* it only tells what it has moved since the last time */
        mouse_x += mouse->dx, mouse_y += mouse->dy, mouse_wheel += mouse->dz;
    if (++blanks - alive == STUCK && film.file == FILEHND_INVALID)
        Tell("STUCK", 0, 0);
    late = maple_state.dma_in_progress && maple_state.dma_cntr == done ? late + 1 : 0;
    done = maple_state.dma_cntr;
    if (late < LOST)
        return;
    late = 0;
    lost_pads++;
    maple_dma_stop();
    maple_dma_irq_hnd(0, &maple_state);
}

/* A SD card in the serial port, FAT16 or FAT32: another place for the missions of the editor, in the folder TENCHU, with the same bytes as in the
 * VMU. It is only in use from OpenCard() to CloseCard(), so that it can be taken out at any other time */
#define SD_FOLDER "/sd/TENCHU"
static int OpenCard(uint32_t how) {
    static kos_blockdev_t disk; /* it is used until CloseCard() */
    uint8_t type;
    if (sd_init() != 0)
        return 0;
    if (sd_blockdev_for_partition(0, &disk, &type) == 0 && fs_fat_init() == 0 && fs_fat_mount("/sd", &disk, how) == 0)
        return 1;
    sd_shutdown();
    return 0;
}
static int CloseCard(void) {
    int result = fs_fat_sync("/sd");
    fs_fat_unmount("/sd");
    sd_shutdown();
    return result;
}
static void CardPath(char *path, const char *name) { sprintf(path, SD_FOLDER "/%s.VMS", name); }
/* WALK_CARD_NONE: there is no card */
static int WriteCard(const char *name, const void *bytes, int size) {
    char path[48];
    if (!OpenCard(FS_FAT_MOUNT_READWRITE))
        return WALK_CARD_NONE;
    file_t file = fs_open(SD_FOLDER, O_RDONLY | O_DIR);
    if (file == FILEHND_INVALID)
        fs_mkdir(SD_FOLDER);
    else
        fs_close(file);
    CardPath(path, name);
    fs_unlink(path);
    file = fs_open(path, O_WRONLY | O_CREAT | O_TRUNC);
    int right = file != FILEHND_INVALID && fs_write(file, bytes, size) == size;
    if (file != FILEHND_INVALID && fs_close(file) != 0)
        right = 0;
    return CloseCard() == 0 && right ? WALK_CARD_DONE : WALK_CARD_WRONG;
}
static void *ReadCard(const char *name, int *size) {
    enum { LEAST = 128 + 512, MOST = 128 * 512 /* all of a VMU */ };
    char path[48];
    void *bytes = NULL;
    if (!OpenCard(FS_FAT_MOUNT_READONLY))
        return NULL;
    CardPath(path, name);
    file_t file = fs_open(path, O_RDONLY);
    if (file != FILEHND_INVALID) {
        *size = fs_total(file);
        if (*size >= LEAST && *size <= MOST && (bytes = malloc(*size)) && fs_read(file, bytes, *size) != *size) {
            free(bytes);
            bytes = NULL;
        }
        fs_close(file);
    }
    CloseCard();
    return bytes;
}

/* The mission of a file of the VMU, 0 if it is another thing: the VMU Manager of DreamShell copies TM0123abc.VMS as "TM0123abc.VM", the first 12
 * letters, and others can fill with spaces or change to capitals */
static int MissionName(char name[13], const char *filename) {
    snprintf(name, 13, "%.12s", filename);
    for (int end = strlen(name); end > 0 && name[end - 1] == ' '; end--)
        name[end - 1] = 0;
    if (strncmp(name, "TM", 2) || strlen(name) < 9 || (name[9] && strcasecmp(name + 9, ".VM")))
        return 0;
    name[9] = 0;
    for (int i = 2; name[i]; i++)
        name[i] = tolower((unsigned char)name[i]);
    return 1;
}
/* The name that a mission has in this VMU */
static void NameInVmu(maple_device_t *vmu, const char *name, char stored[13]) {
    vmu_dir_t *files = NULL;
    int count = 0;
    char mission[13];
    snprintf(stored, 13, "%s", name);
    if (vmufs_readdir(vmu, &files, &count) < 0)
        return;
    for (int i = 0; i < count; i++)
        if (MissionName(mission, files[i].filename) && !strcmp(mission, name)) {
            snprintf(stored, 13, "%.12s", files[i].filename);
            break;
        }
    free(files);
}

static int SaveFile(maple_device_t *where, const char *name, const char *about, void *data, int size) {
    vmu_pkg_t package = {.desc_short = "TENCHU", .app_id = "TENCHU", .icon_cnt = 1, .data = data, .data_len = size};
    /* a white star of four points, as those that are thrown, over black */
    static uint8_t icon[32 * 32 / 2], *bytes;
    for (int i = 0; i < 32 * 32; i++) {
        int x = abs(2 * (i % 32) - 31), y = abs(2 * (i / 32) - 31), seen = x * y < 60 && x * x + y * y > 30;
        icon[i / 2] = i & 1 ? icon[i / 2] | seen : seen << 4;
    }
    snprintf(package.desc_long, sizeof(package.desc_long), "%s", about);
    package.icon_pal[0] = 0xF000, package.icon_pal[1] = 0xFFFF;
    package.icon_data = icon;
    if (vmu_pkg_build(&package, &bytes, &size) != 0)
        return WALK_CARD_WRONG;
    maple_device_t *vmu;
    for (int i = 0; !where && (vmu = maple_enum_type(i, MAPLE_FUNC_MEMCARD)); i++)
        if (vmufs_free_blocks(vmu) >= (size + 511) / 512)
            where = vmu;
    char stored[13];
    if (where)
        NameInVmu(where, name, stored);
    int result = !where ? WALK_CARD_FULL : vmufs_write(where, stored, bytes, size, VMUFS_OVERWRITE) < 0 ? WALK_CARD_WRONG : WALK_CARD_DONE;
    if (card.operation == WALK_CARD_WRITE) { /* a mission, in the SD card too: it is enough when there is no room in the VMU */
        int copied = WriteCard(name, bytes, size);
        result = copied == WALK_CARD_NONE || (copied == WALK_CARD_DONE && result != WALK_CARD_FULL) ? result : copied;
    }
    free(bytes);
    return result;
}

/* Those that are called TM and seven letters, once each */
static void ListName(WalkCardList *list, const char *name) {
    int k = 0;
    if (list->count >= WALK_CARD_FILES)
        return;
    while (k < list->count && strcmp(list->names[k], name))
        k++;
    if (k == list->count)
        strcpy(list->names[list->count++], name);
}
static int ListFiles(WalkCardList *list) {
    maple_device_t *vmu;
    int result = WALK_CARD_NONE;
    list->count = 0;
    for (int i = 0; (vmu = maple_enum_type(i, MAPLE_FUNC_MEMCARD)); i++) {
        vmu_dir_t *files = NULL;
        int count = 0;
        if (vmufs_readdir(vmu, &files, &count) < 0) {
            result = result == WALK_CARD_NONE ? WALK_CARD_WRONG : result;
            continue;
        }
        result = WALK_CARD_DONE;
        for (int j = 0; j < count; j++) {
            char name[13];
            if (MissionName(name, files[j].filename))
                ListName(list, name);
        }
        free(files);
    }
    /* shortcut: the game lists 15 and those of the VMU go first, pages when somebody has more in the SD card */
    if (result == WALK_CARD_DONE && list->count < WALK_CARD_FILES && OpenCard(FS_FAT_MOUNT_READONLY)) {
        file_t folder = fs_open(SD_FOLDER, O_RDONLY | O_DIR);
        const dirent_t *entry;
        while (folder != FILEHND_INVALID && (entry = fs_readdir(folder))) {
            char name[13];
            if (strlen(entry->name) != 13 || strcasecmp(entry->name + 9, ".VMS"))
                continue;
            if (MissionName(name, entry->name)) /* a PC can have changed the letters */
                ListName(list, name);
        }
        if (folder != FILEHND_INVALID)
            fs_close(folder);
        CloseCard();
    }
    return result;
}

static void *CardWork(void *unused) {
    WalkCardFile *mission = card.operation >= WALK_CARD_READ ? card.data : NULL;
    const char *name = mission ? mission->name : "TENCHU.SAV";
    maple_device_t *vmu, *where = NULL;
    vmu_pkg_t package;
    int result = WALK_CARD_NONE, size;
    void *file = NULL;
    char stored[13];

    (void)unused;
    maple_device_t *pack = maple_enum_type(0, MAPLE_FUNC_PURUPURU);
    if (pack) {
        const purupuru_effect_t none = {.motor = 1};
        for (int i = 0; i < 20 && purupuru_rumble(pack, &none) != MAPLE_EOK; i++)
            thd_sleep(10);
        thd_sleep(100); /* until it is still */
    }
    card.alone = 1;
    thd_sleep(40); /* the last answers */
    if (card.operation == WALK_CARD_LIST) {
        card.result = ListFiles(card.data);
        return NULL;
    }
    for (int i = 0; !file && (vmu = maple_enum_type(i, MAPLE_FUNC_MEMCARD)); i++) {
        result = WALK_CARD_EMPTY;
        NameInVmu(vmu, name, stored);
        if (vmufs_read(vmu, stored, &file, &size) < 0)
            file = NULL;
        else
            where = vmu;
    }
    if (card.operation == WALK_CARD_READ && !file && result != WALK_CARD_NONE)
        file = ReadCard(name, &size);
    if ((card.operation == WALK_CARD_LOAD || card.operation == WALK_CARD_READ) && file) {
        int room = mission ? mission->size : card.size;
        result = WALK_CARD_WRONG;
        if (vmu_pkg_parse(file, size, &package) == 0 && package.data_len > 0 && package.data_len <= room) { /* that of a game from before the editor is shorter */
            if (!mission)
                memset(card.data, 0, card.size);
            else
                mission->size = package.data_len;
            memcpy(mission ? mission->bytes : card.data, package.data, package.data_len);
            result = WALK_CARD_DONE;
        }
    } else if (card.operation == WALK_CARD_SAVE && result != WALK_CARD_NONE)
        result = SaveFile(where, name, "TENCHU: STEALTH ASSASSINS", card.data, card.size);
    else if (card.operation == WALK_CARD_WRITE && result != WALK_CARD_NONE)
        result = SaveFile(where, name, mission->title, mission->bytes, mission->size);
    else if (card.operation == WALK_CARD_DELETE && result != WALK_CARD_NONE) {
        for (int i = 0; result != WALK_CARD_WRONG && (vmu = maple_enum_type(i, MAPLE_FUNC_MEMCARD)); i++) {
            NameInVmu(vmu, name, stored);
            int deleted = vmufs_delete(vmu, stored); /* -1: it was not in this one */
            result = deleted == 0 ? WALK_CARD_DONE : deleted < -1 ? WALK_CARD_WRONG : result;
        }
        if (result != WALK_CARD_WRONG && OpenCard(FS_FAT_MOUNT_READWRITE)) { /* or it would go on being in the list */
            char path[48];
            CardPath(path, name);
            int deleted = fs_unlink(path);
            result = CloseCard() != 0 ? WALK_CARD_WRONG : deleted == 0 ? WALK_CARD_DONE : result;
        }
    }
    free(file);
    card.result = result;
    return NULL;
}

static int Card(int operation, void *data, int size) {
    if (operation == WALK_CARD_PRESENT) {
        int there = 0;
        maple_device_t *vmu;
        for (int i = 0; (vmu = maple_enum_type(i, MAPLE_FUNC_MEMCARD)); i++)
            there |= 1 << (vmu->port * 6 + vmu->unit);
        return there;
    }
    enum { SEEN = 60 /* vblanks, once it is over */ };
    int writes = operation == WALK_CARD_SAVE || operation == WALK_CARD_WRITE;
    if (writes || (operation == WALK_CARD_WAIT && card.result == WALK_CARD_BUSY && (card.operation == WALK_CARD_SAVE || card.operation == WALK_CARD_WRITE))) {
        saving_until = VSync(-1) + SEEN;
        if (writes) /* before anything keeps the VMU busy */
            radar_next = 0;
        if (writes)
            Radar(); /* the editor waits without drawing */
    }
    if (operation == WALK_CARD_WAIT) {
        if (card.result == WALK_CARD_BUSY) {
            enum { MOST = 900 /* vblanks, and 10 s after them it is Tell() */ };
            if (blanks - card.since < MOST)
                alive = blanks;
            thd_pass();
        }
        if (song.playing) /* the editor waits here, without showing anything meanwhile */
            snd_stream_poll(stream);
        return card.result;
    }
    card.operation = operation, card.data = data, card.size = size;
    card.since = blanks, failures = 0, card.alone = 0;
    card.result = WALK_CARD_BUSY;
    if (!thd_create(true, CardWork, NULL))
        card.result = WALK_CARD_WRONG;
    return card.result;
}

/* The programs of the PS1 go on to one another; here main() starts again */
static jmp_buf programs;
static void Process(int next) { longjmp(programs, next); }

int main(void) {
    static const WalkSystem system = {
        .open = OpenModel,
        .read = Load,
        .frame = SceneFrame,
        .play = Play,
        .glyph = Glyph,
        .pad = MenuPad,
        .playing = Playing,
        .movie = Movie,
        .process = Process,
        .card = Card,
        .play_pad = ReadPad,
        .stage = BuildStage,
        .key = Key,
    };
    static int layout;

    game = thd_current;
    assert_set_handler(BadAssert);
    static const irq_t bad[] = {EXC_DATA_ADDRESS_READ, EXC_DATA_ADDRESS_WRITE, EXC_ILLEGAL_INSTR, EXC_SLOT_ILLEGAL_INSTR, EXC_DTLB_MISS_READ, EXC_DTLB_MISS_WRITE};
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++)
        irq_set_handler(bad[i], Crash, NULL);

    /* Before the sounds, which take what is left of the memory of the AICA */
    stream = snd_stream_init() < 0 ? SND_STREAM_INVALID : snd_stream_alloc(MoreMusic, MUSIC_BUFFER);
    if (stream == SND_STREAM_INVALID || !thd_create(true, Reader, NULL))
        Stop("no music");
    Psyz_AudioInit();
    if (Psyz_GpuSetVramCopy(1) < 0)
        Stop("no memory for the VRAM");
    ResetGraph(0);
    PadInit(0);
    vblank_handler_add(WatchPads, NULL);
    InitGeom();
    SetGeomOffset(WIDTH / 2, HEIGHT / 2);
    SetGeomScreen(SCREEN);
    Screens(WIDTH);
    for (int i = 0; i < 2; i++) {
        frames[i].packets = malloc((MAX_PRIMITIVES + 2 * WALK_MAX_PACKETS) * MAD_PACKET_BYTES);
        if (!frames[i].packets)
            Stop("no memory for the packets");
    }
    SetDispMask(1);
    ReadFont();
    Psyz_DcAudioToggle();
    srand(rtc_unix_secs());
    StageID = START_STAGE; /* before what the game remembers is made from it */
    WalkSetup(&system);
    latin = Load("font.bin");
    if (latin.size != 224 * (1 + WALK_GLYPH * WALK_GLYPH / 2))
        Stop("bad font.bin");
    tables = Load("main.dat");
    if (WalkTables(&tables) < 0)
        Stop("bad main.dat");

    MenuRecover();

    int last = setjmp(programs);
    if (!last)
        last = START_PROCESS;
    SkipTime();
    int next = last ? MenuNext(last) : MENU_TO_TITLE;
    if (next != MENU_TO_REPLAY) {
        static int character;
        if (!last && CHARACTER < 0)
            for (int which = WALK_LOGO; which <= WALK_OPENING; which++)
                Movie(which);
        if (next == MENU_TO_TITLE)
            character = !last && CHARACTER >= 0 ? CHARACTER : MenuTitle();
        MenuLoading();
        layout = LoadStage(character);
        SkipTime();
    }
    MenuItems(layout);
    Textures();
    WalkRestart();
    SkipTime();
    for (;;) {
        unsigned pad = ReadPad();
        for (int now = VSync(-1) / 2; steps < now; steps++)
            WalkStep(pad), Rumble(WalkRumble());
        Draw();
        Wait();
    }
}
