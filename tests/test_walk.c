/* Host test of the characters, 32-bit as the game keeps pointers in its files: the player moves,
 * kills the enemies, which patrol, see it and fight, stays on the map whatever is pressed, and a corrupted area map that passes
 * the checks never makes the game read outside of it.
 * Usage: test_walk <extracted files> <RIKIMARU or AYAME> <layout, 1 to 3> [story, a seed: 0 also goes
 * through it all and through the screens; or c: only the controls] */
typedef unsigned char u_char;
extern int printf(const char *, ...), sprintf(char *, const char *, ...), strcmp(const char *, const char *);
extern int rand(void), abs(int);
extern char *strcpy(char *, const char *), *strchr(const char *, int);
extern void *memset(void *, int, unsigned), *malloc(unsigned), *memcpy(void *, const void *, unsigned), free(void *), exit(int);
extern void srand(unsigned), *fopen(const char *, const char *);
extern unsigned fread(void *, unsigned, unsigned, void *);
extern int fclose(void *), setvbuf(void *, char *, int, unsigned);
extern void *stdout;
extern double fabs(double), sin(double), cos(double), atan2(double, double), sqrt(double), rint(double);
#include "../src/walk.h"
#include "../third_party/psyz/psyz/src/dc/dc_trigger.h"

#define CHECK(x) do { if (!(x)) { printf("%s:%d: %s\n", __FILE__, __LINE__, #x); exit(1); } } while (0)
#define TURN (3.14159265358979 / 2048)
enum { UP = 1 << 12, RIGHT = 1 << 13, DOWN = 1 << 14, LEFT = 1 << 15, CIRCLE = 1 << 5, CROSS = 1 << 6, SQUARE = 1 << 7,
       TRIANGLE = 1 << 4, NEXT = 1 << 1, OTHER = 1 << 0, LOOK = 1 << 2, START = 1 << 11, SELECT = 1 << 8, MENU = 0x10, MAIN = 0x11 };
extern char tenchu_state[];

extern short Humans, *HumanGroup[]; /* the type, the state, and in the fifth place the life */
extern long GameClock;
extern short ItemCursor;
extern void *StageEvent, *Event[2], *StagePlayer;
/* The bosses go before the player in the list of the game: here it is always number 0 */
static void PlayerFirst(void) {
    for (int i = 0; i < Humans; i++)
        if (HumanGroup[i] == StagePlayer) HumanGroup[i] = HumanGroup[0], HumanGroup[0] = StagePlayer;
}
static unsigned locking; /* WALK_LOCK, once LockOn() has pressed it: it only locks while it is held */
static void Restart(void) {
    locking = 0;
    WalkRestart();
    PlayerFirst();
}
#define LIFE(human) HumanGroup[human][4]


static const char *folder;

/* libsnd: finds each sound in the bank as SsUtKeyOnV() does, for the sanitizer to see */
static const u_char *bank;
static int played[128 * 16], silent;
extern void *StageSE;
extern short PlaySE(void *, short, long);
void SsInit(void) {}
void SsSetTickMode(long mode) {}
static int started;
void SsStart(void) { CHECK(!started++); }
void SsSetMVol(short left, short right) {}
void SsSetStereo(void) {}
void SsSetMono(void) {}
short SsVabOpenHead(u_char *head, short id) { bank = head; return 0; }
short SsVabTransBody(u_char *body, short id) {
    const unsigned short *lengths = (const unsigned short *)body - 256;
    unsigned size = 0;
    for (int i = 0; i <= *(short *)(bank + 22); i++) size += lengths[i] * 8;
    return size ? body[size - 1] & 0 : 0;
}
short SsVabTransCompleted(short wait) { return 1; }
void SsVabClose(short id) {}
void SetDispMask(int on) {}
void SsUtAllKeyOff(short mode) {}
unsigned short GetClut(int x, int y) { return y << 6 | x >> 4; }
unsigned short GetTPage(int mode, int blend, int x, int y) { return mode << 7 | blend << 5 | (y & 256) >> 4 | x >> 6; }
short SsUtAutoPan(short voice, short from, short to, short time) { CHECK(from == 64 && to >= 0 && to <= 127 && time == 1); return 0; }
short SsUtKeyOnV(short voice, short id, short program, short tone, short note, short fine, short left, short right) {
    CHECK(voice >= 0 && voice < 24 && program < 128 && tone < 16 && left >= 0 && left <= 127 && right == left);
    bank = *(u_char **)((char *)StageSE + 4); /* it has been moved */
    int before = 0;
    for (int i = 0; i < program; i++) before += bank[32 + i * 16] != 0;
    if (*(short *)(bank + 2080 + (before * 16 + tone) * 32 + 22) == 0) { silent++; return -1; }
    played[program << 4 | tone]++;
    return voice;
}

/* PsyZ */
int rsin(int a) { return rint(sin(a * TURN) * 4096); }
int rcos(int a) { return rint(cos(a * TURN) * 4096); }
long ratan2(long y, long x) { return rint(atan2(y, x) / TURN); }
long SquareRoot0(long a) { return a > 0 ? sqrt(a) : 0; }
void *RotMatrixYXZ(short *angle, short *m) {
    double sx = sin(angle[0] * TURN), cx = cos(angle[0] * TURN), sy = sin(angle[1] * TURN);
    double cy = cos(angle[1] * TURN), sz = sin(angle[2] * TURN), cz = cos(angle[2] * TURN);
    double r[9] = {cy * cz + sy * sx * sz, sy * sx * cz - cy * sz, sy * cx, cx * sz, cx * cz, -sx,
                   cy * sx * sz - sy * cz, sy * sz + cy * sx * cz, cy * cx};
    for (int i = 0; i < 9; i++) m[i] = rint(r[i] * 4096);
    return m;
}

void *RotMatrix(short *angle, short *m) { /* turns around z last */
    double sx = sin(angle[0] * TURN), cx = cos(angle[0] * TURN), sy = sin(angle[1] * TURN);
    double cy = cos(angle[1] * TURN), sz = sin(angle[2] * TURN), cz = cos(angle[2] * TURN);
    double r[9] = {cy * cz, -cy * sz, sy, cx * sz + sx * sy * cz, cx * cz - sx * sy * sz, -sx * cy,
                   sx * sz - cx * sy * cz, sx * cz + cx * sy * sz, cx * cy};
    for (int i = 0; i < 9; i++) m[i] = rint(r[i] * 4096);
    return m;
}
void *ScaleMatrix(short *m, const int *scale) {
    for (int i = 0; i < 9; i++) m[i] = m[i] * scale[i % 3] >> 12;
    return m;
}
void *MulMatrix(short *a, const short *b) {
    short in[9];
    memcpy(in, a, sizeof(in));
    for (int i = 0; i < 9; i++) a[i] = (in[i / 3 * 3] * b[i % 3] + in[i / 3 * 3 + 1] * b[i % 3 + 3] + in[i / 3 * 3 + 2] * b[i % 3 + 6]) >> 12;
    return a;
}
void VectorNormalSS(const short *in, short *out) {
    double length = sqrt((double)in[0] * in[0] + (double)in[1] * in[1] + (double)in[2] * in[2]);
    for (int i = 0; i < 3; i++) out[i] = length ? rint(in[i] * 4096 / length) : 0;
}

static const char *const voice_names[] = {"en", "ja", "fr", "it"};
static MotionFile Load(const char *name) {
    MotionFile file;
    char path[200];
    void *f = 0;
    for (int n = StageID ? 0 : 3; n < 6 && !f; n++) { /* as Place() of main.c */
        char there[12] = "";
        if (n < 3) sprintf(there, "stage%d/", StageID + 1);
        if (n % 3 == 0) sprintf(path, "%s/%s/%s%s", folder, (const char *[]){"es", "en", "ja", "fr", "it", "pt"}[WalkLanguage], there, name);
        if (n % 3 == 1) sprintf(path, "%s/voice/%s/%s%s", folder, voice_names[WalkVoices], there, name);
        if (n % 3 == 2) sprintf(path, "%s/%s%s", folder, there, name);
        f = fopen(path, "rb");
    }
    if (!f) printf("there is no %s\n", name);
    CHECK(f);
    file.data = malloc(1 << 20);
    file.size = fread(file.data, 1, 1 << 20, f);
    fclose(f);
    return file;
}

static MotionFile Copy(MotionFile file) {
    MotionFile copy = {malloc(file.size), file.size}; /* exact size, for the sanitizer */
    memcpy(copy.data, file.data, file.size);
    return copy;
}

static const char *who;
static MotionFile Own(const char *name) {
    char path[40];
    sprintf(path, "%s/%s", who, name);
    return Load(path);
}
static MotionFile Read(const char *name) {
    MotionFile file = Load(name), copy = Copy(file);
    free(file.data);
    return copy;
}

static const WalkModel *Open(const char *name) {
    static struct { char name[32]; WalkModel model; int parent[32]; short offset[32][3]; } cache[400]; /* as many as main.c */
    static int count;
    int i, j, k;
    for (i = 0; i < count; i++) if (!strcmp(cache[i].name, name)) return &cache[i].model;
    CHECK(count < 400);
    count++;
    strcpy(cache[i].name, name);
    const short *file = Load(name).data, *piece = file + 4;
    for (j = 0; j < file[2]; j++, piece += 8) {
        cache[i].parent[j] = -1;
        memcpy(cache[i].offset[j], piece + 2, 6);
        for (k = 0; k < j; k++) if (file[4 + k * 8 + 1] == piece[0]) cache[i].parent[j] = k;
    }
    cache[i].model = (WalkModel){file[2], cache[i].parent, cache[i].offset, file};
    return &cache[i].model;
}

static int character;
static MotionFile motion[3], area, tables, layout, images, events, scenes, construction, scrolls, chart, boss;

static int frames, plays[64], play_count; /* since the last Story */
static int skipping, went; /* the program that the game went on to last */
static int limit; /* the frame from which it is start, if not 0 */
static unsigned answer;    /* what is pressed again and again on the screens; at random if 0 */
static int standing;
static void CheckDrawing(void);
static int verses; /* that are seen at once, at the most */
extern char *TANKA_SPRITES_[6];
static void Frame(void) {
    int seen = 0;
    for (int i = 0; i < 6 && TANKA_SPRITES_[i] && StageID == 10; i++) seen += !(TANKA_SPRITES_[i][0x5A] & 1);
    verses = seen > verses ? seen : verses;
    frames++;
    CheckDrawing();
    if (skipping) WalkSkipScene();
}
enum { WAITS = 1 << 30 };
static const unsigned *script; /* or each of these, released before, up to 0; WAITS is nothing for as long as the options slide */
static unsigned Pad(void) {
    static const unsigned some[] = {CIRCLE, CIRCLE, RIGHT, LEFT, DOWN, UP, CROSS, 0};
    static unsigned calls, pad, part;
    if (script && *script) {
        unsigned now = part & 4 ? *script : 0;
        if (now == WAITS) now = 0;
        if (++part % (*script == WAITS ? 64 : 8) == 0) script++;
        return now;
    }
    if (calls++ % 4 == 0) pad = calls & 4 ? 0 : limit && frames > limit ? START : answer ? answer : some[rand() % 8];
    return pad;
}
static void *out[5];
static void Process(int next) { went = next; __builtin_longjmp(out, 1); }
static void Play(int id, int repeats) { if (id >= 0) plays[play_count++ & 63] = id; CHECK(id >= 100 || !repeats); }
static int heard; /* of what is said before the mission, a frame after another */
static int Playing(void) { heard = heard < 0 ? 0 : heard + 5; if (heard > 1000) heard = -1; return heard; }
static int movies[WALK_CREDITS + 1];
static void Movie(int which) { CHECK(which > WALK_LOGO && which <= WALK_CREDITS); movies[which]++; } /* main.c plays the logos */
/* The VMU: it takes a while; `inserted` 0 is that there is none */
static u_char stored[8192];
static int stored_size, inserted = 1, saves;
static int Card(int operation, void *data, int size) {
    static int left, result;
    if (operation == WALK_CARD_WAIT) return left-- > 0 ? WALK_CARD_BUSY : result;
    CHECK(size > 100 && size <= (int)sizeof(stored));
    left = 5;
    result = !inserted ? WALK_CARD_NONE : operation == WALK_CARD_LOAD && stored_size == 0 ? WALK_CARD_EMPTY : WALK_CARD_DONE;
    if (result != WALK_CARD_DONE) return result;
    if (operation == WALK_CARD_SAVE) memcpy(stored, data, stored_size = size), saves++;
    else { CHECK(size == stored_size); memcpy(data, stored, size); }
    return WALK_CARD_DONE;
}
static int corrupting, glyphs;
static int Glyph(unsigned code, unsigned short *pixels) {
    if (WalkLanguage == WALK_JAPANESE) CHECK(corrupting || (code >> 15 == 1 && code & 0xFF)); /* that somebody writes too: any */
    else CHECK(corrupting || (code >= 32 && code < 256 && !(code >= 'a' && code <= 'z'))); /* in capitals */
    glyphs++;
    memset(pixels, 0, WALK_GLYPH * WALK_GLYPH * 2);
    return code > 255 ? WALK_GLYPH : 12;
}
int LoadImage(const short *at, const unsigned short *pixels) {
    if (WalkMenu) CHECK(at[0] >= 0 && at[2] > 0 && at[0] + at[2] <= 1024 && at[1] >= 0 && at[3] > 0 && at[1] + at[3] <= 512);
    else CHECK(at[0] >= 768 && at[0] + at[2] <= 1008 && at[1] >= 0 && at[1] + at[3] <= 256); /* the subtitles and the legend of the pause */
    return pixels[at[2] * at[3] - 1];
}
int DrawSync(int mode) { return 0; }
void SsSetSerialVol(char which, short left, short right) { CHECK(which == 0 && left >= 0 && left < 128); }
static int copies; /* that the game keeps of them, at the right of the VRAM */
static int moves; /* of the water: into the two textures of the map, 32 x 32 */
int MoveImage(const short *from, int x, int y) {
    CHECK(from[0] >= 0 && from[1] >= 0 && from[2] == 32 && from[3] == 32 && from[0] + 32 <= 1024 && from[1] + 32 <= 512);
    moves += (x == 704 && y == 320) || (x == 736 && y == 256);
    copies += x >= 832 && x < 896 && y >= 256;
    return 0;
}

/* The .VAB of the stage, and copies of it with something changed in its tables */
static void CheckSounds(void) {
    MotionFile sounds = Own("sounds.vab");
    int rejected = 0;
    for (int n = 0; n < 1000; n++) {
        MotionFile copy = sounds;
        if (n % 7 == 1) copy.size = rand() % (n & 1 ? sounds.size : 14000);
        copy = Copy(copy);
        unsigned at = rand() % (n & 1 ? 32 : 2080 + 21 * 512 + 512);
        if (n && at < copy.size) ((u_char *)copy.data)[at] = rand();
        if (WalkSound(&copy) < 0) {
            CHECK(n);
            rejected++;
            free(copy.data);
            continue;
        }
        for (int id = 0; id < 2048; id++) PlaySE(StageSE, id, 127);
    }
    sounds = Copy(sounds);
    CHECK(WalkSound(&sounds) == 0);
    bank = *(u_char **)((char *)StageSE + 4);
    memset(played, 0, sizeof(played));
    silent = 0;
    printf("walk: 1000 corrupted sound banks, %d rejected\n", rejected);
    srand(1); /* the game uses it too: as if this had not been here */
}

static int Init(MotionFile map) {
    static MotionFile old[4], shown;
    MotionFile before = shown; /* they change with the language */
    shown = Copy(images);
    MotionFile last[3] = {old[0], old[1], old[2]};
    for (int i = 0; i < 3; i++) old[i] = Copy(motion[i]);
    if (!old[3].data) old[3] = Copy(tables); /* only once, as main.c: it keeps what the last time left in it */
    CHECK(MotionLoad(&old[0], &old[1], &old[2]) == 0);
    static MotionFile ship;
    MotionFile left = ship;
    ship = StageID == WALK_SHIP ? Copy(boss) : (MotionFile){0};
    WalkFiles files = {map, ship, old[3], layout, shown, character, events, Copy(scenes), construction, scrolls, chart};
    int result = WalkInit(&files);
    for (int i = 0; i < 3; i++) free(last[i].data); /* after it, as main.c */
    free(left.data);
    if (result == 0) free(before.data), PlayerFirst();
    return result;
}

static int most_objects, most_packets;

static void CheckDrawing(void) {
    const void *matrix;
    const WalkModel *object;
    int count, n;
    unsigned hidden;
    for (n = 0; (object = WalkObject(n, &matrix, &hidden)); n++) CHECK(object->pieces == 1 || (WalkMenu && hidden));
    if (WalkMenu && n >= 30) { /* the two to choose from: the first piece is the waist, over the feet at 800 */
        WalkObject(0, &matrix, &hidden);
        CHECK(((const int *)matrix)[6] < 300);
        standing++;
    }
    if (n > most_objects) most_objects = n;
    const WalkPacket *packet = WalkPackets(&count);
    if (count > most_packets) most_packets = count;
    for (; count--; packet++) {
        int code = packet->words[0] >> 24 & ~2;
        CHECK(packet->depth >= 0 && packet->depth <= 5000);
        CHECK(packet->length == (code == 0x40 ? 3 : code == 0x28 ? 5 : code == 0x2C ? 9 : code == 0x3C ? 12 : 0));
    }
}

/* and from the start when it goes on to another program */
static void Step(unsigned pad) {
    if (!__builtin_setjmp(out)) WalkStep(pad | locking);
    else WalkRestart();
}

static int Steps(int count, unsigned pad) {
    int from[3], eye[3];
    const int *at = WalkPosition();
    memcpy(from, at, sizeof(from));
    while (count--) {
        Step(pad);
        PlayerFirst();
        WalkCamera(eye);
        CheckDrawing();
        unsigned hidden;
        const WalkModel *model;
        for (int n = 0, piece; (model = WalkCharacter(n, &hidden)); n++)
            for (int i = 0; i < 2; i++) {
                const void *matrix;
                CHECK(!WalkWeapon(i, &piece, &matrix) || piece < model->pieces);
            }
    }
    at = WalkPosition(); /* another one if it has died and started again */
    return sqrt((double)(at[0] - from[0]) * (at[0] - from[0]) + (double)(at[2] - from[2]) * (at[2] - from[2]));
}

/* Presses each pad state for 2 steps from the start, and then waits for that motion */
static int Does(int motion, unsigned hold, const unsigned *pads) {
    Restart();
    Steps(40, 0);
    for (; *pads != ~0u; pads++) Steps(2, *pads);
    for (int i = 0; i < 8; i++, Steps(1, hold)) if (WalkMotion() == motion) return 1;
    printf("motion %x instead of %x\n", WalkMotion(), motion);
    return 0;
}
#define DOES(motion, hold, ...) CHECK(Does(motion, hold, (const unsigned[]){__VA_ARGS__, ~0u}))

/* Puts the player, by magic, at some distance of an enemy, as if it had always been there */
static void Meet(int human, int angle, int distance) {
    const int *enemy = *(int **)((char *)HumanGroup[human] + 0x38);
    int *at = (int *)WalkPosition();
    at[0] = enemy[0] - rsin(angle) * distance / 4096;
    at[1] = enemy[1];
    at[2] = enemy[2] - rcos(angle) * distance / 4096;
    memcpy((char *)HumanGroup[0] + 0x48, at, 12); /* where it was, for the walls */
    GameClock = 0; /* wakes up those around, who otherwise do it when somebody comes from afar */
}
#define PHASE(human) (HumanGroup[human][2] & 3) /* 0: calm, 1: suspicious, 2: alert, 3: searching */
#define ANGLE(human) (*(short **)((char *)HumanGroup[human] + 0x3c))[1]

/* Stands before each enemy, or behind it: how many notice, and how many draw blood */
static void Provoke(int behind, int *enemies, int *alerted, int *hurt) {
    *enemies = *alerted = *hurt = 0;
    for (int i = 1; ; i++) {
        Restart();
        if (i >= Humans) break;
        if (LIFE(i) < 0) continue;
        ++*enemies;
        Meet(i, ANGLE(i) + behind, 2000);
        int seen = 0, life = LIFE(0), blood = 0;
        for (int step = 0; step < (behind ? 30 : 600) && !blood; step++) {
            Steps(1, 0);
            seen |= PHASE(i) == 2;
            blood = LIFE(0) < life;
        }
        *alerted += seen;
        *hurt += blood;
    }
}

/* How many of those with a path walk along it */
static void Patrol(int *paths, int *walkers) {
    *paths = *walkers = 0;
    for (int i = 1; ; i++) {
        Restart();
        if (i >= Humans) break;
        if (*(void **)((char *)HumanGroup[i] + 0x70) == 0) continue;
        ++*paths;
        Meet(i, ANGLE(i) + 2048, 6000);
        const int *enemy = *(int **)((char *)HumanGroup[i] + 0x38);
        int x = enemy[0], z = enemy[2], far = 0;
        for (int step = 0; step < 400; step++) {
            LIFE(0) = 100;
            Steps(1, 0);
            far |= abs(enemy[0] - x) + abs(enemy[2] - z) > 1000;
        }
        *walkers += far;
    }
}

/* Uses one of 5 items before the first enemy. Returns HITS, HEALS or COMES (somebody new), or 0 */
enum { HITS = 1, HEALS = 2, COMES = 4 };
static int Use(int item) {
    int human = 1, before;
    Restart();
    while (LIFE(human) < 0) human++; /* the ones of the scenes */
    before = Humans;
    u_char *items = (u_char *)HumanGroup[0] + 0xB4;
    for (int i = 0; i < 26; i++) items[i] = i == item ? 5 : 0;
    ItemCursor = item;
    Meet(human, ANGLE(human) + 2048, 2500);
    ANGLE(0) = ANGLE(human);
    int life = LIFE(human);
    Steps(40, 0);
    LIFE(0) = 50;
    went = 0;
    Steps(4, TRIANGLE);
    int least = LIFE(human), most = LIFE(0);
    for (int i = 0; i < 300; i++) {
        Steps(1, 0);
        if (human < Humans && LIFE(human) < least) least = LIFE(human);
        if (LIFE(0) > most) most = LIFE(0);
    }
    int left = ((u_char *)HumanGroup[0] + 0xB4)[item];
    /* 10 waits for a death; and some can kill whoever uses them, who then starts again */
    if (!went && left != (item == 10 ? 5 : 4)) printf("item %d: %d left\n", item, left), exit(1);
    if (went) printf("item %d kills the player\n", item);
    return (least < life) * HITS | (most > 50) * HEALS | (Humans > before) * COMES;
}

static int Find(int type) {
    for (int i = 0; i < Humans; i++) if (HumanGroup[i][0] == type) return i;
    return 0;
}

static void Put(int x, int z) {
    int *at = (int *)WalkPosition();
    at[0] = x, at[1] = 0, at[2] = z;
    memcpy((char *)HumanGroup[0] + 0x48, at, 12);
}

static void Kill(int type) {
    int enemy = Find(type);
    CHECK(enemy && LIFE(enemy) > 0); /* its scene has brought it */
    for (int hit = 0; hit < 60 && LIFE(Find(type)) > 0; hit++) {
        enemy = Find(type);
        LIFE(0) = 100;
        LIFE(enemy) = 1;
        Meet(enemy, WalkAngle() + 2048, 900);
        Steps(hit ? 2 : 40, 0);
        Steps(1, SQUARE);
        Steps(30, 0);
    }
    Steps(100, 0);
}

/* That these are, in order, the music and the voices since the last time */
static void Played(int line, int count, const int *ids) {
    for (int i = 0; i < count; i++)
        if (count != play_count || plays[i] != ids[i]) {
            printf("line %d: %d played, number %d is %d instead of %d\n", line, play_count, i, plays[i], ids[i]);
            exit(1);
        }
    play_count = 0;
}
#define PLAYED(...) Played(__LINE__, sizeof((int[]){__VA_ARGS__}) / sizeof(int), (const int[]){__VA_ARGS__})

/* That one hits the player, invincible, without taking any life; and then without it */
static void Withstand(int type) {
    int life, blows = 0;
    WalkInvincible = 1;
    LIFE(0) = 20;
    for (int step = 0; step < 900; step++) {
        if (step % 60 == 0) Meet(Find(type), ANGLE(Find(type)), 1200);
        int before = HumanGroup[0][1];
        Steps(1, 0);
        if (step == 0) life = LIFE(0);
        CHECK(LIFE(0) == life && life > 20 && HumanGroup[0][1] != 17);
        blows += before != 16 && HumanGroup[0][1] == 16; /* STAT_DAMAGE */
    }
    WalkInvincible = 0;
    printf("walk: %x hits %d times whoever is invincible\n", type, blows);
    CHECK(blows > 0);
}

/* The first stage, from the house of the merchant to his death */
static void Story(int skip) {
    enum { MERCHANT = 0x80, GUARD = 0x81 };
    skipping = skip;
    play_count = frames = copies = 0;
    Restart();
    int start = WalkPosition()[2];
    Steps(20, 0);
    PLAYED(100);
    CHECK(copies == 2 * 4); /* the screens are drawn over them, so each time that it starts */
    CHECK(LIFE(Find(GUARD)) < 0 && frames == 0);
    Put(2000, 8000);
    Steps(1, 0);
    CHECK(skip ? frames < 200 : frames > 800); /* 28 seconds of voices */
    PLAYED(character ? 13 : 12, 111);
    Withstand(GUARD);
    Kill(GUARD);
    PLAYED(character ? 81 : 80, 100);
    Put(-34000, 5000);
    Steps(1, 0);
    PLAYED(character ? 84 : 83, 111);
    Withstand(MERCHANT);
    Kill(MERCHANT);
    PLAYED(character ? 16 : 15, 110, 100);
    CHECK(WalkPosition()[2] == start && LIFE(Find(GUARD)) < 0); /* won: again from the start */
    printf("walk: the whole story, %d frames of scenes\n", frames);
    /* and lost: the guard has the last word */
    Put(2000, 8000);
    Steps(1, 0);
    play_count = 0;
    Meet(Find(GUARD), ANGLE(Find(GUARD)), 1500);
    for (int i = 0; i < 3000 && LIFE(0) > 0; i++) LIFE(0) = 1, Steps(1, 0);
    CHECK(LIFE(0) <= 0 && Find(GUARD));
    answer = CIRCLE; /* again */
    went = 0;
    Steps(400, 0);
    CHECK(went == MAIN && MenuNext(went) == MENU_TO_REPLAY);
    answer = START;
    printf("walk: after dying in the house:");
    for (int i = 0; i < play_count; i++) printf(" %d", plays[i]);
    printf("\n");
    CHECK(play_count > 0 && plays[play_count - 1] == 100 && LIFE(0) > 0);
}

/* Stories with something changed: rejected, or without reading outside of them */
static void CheckStories(void) {
    MotionFile good[2] = {events, scenes};
    corrupting = 1;
    int rejected = 0;
    for (int n = 0; n < 75; n++) {
        MotionFile bad = good[n & 1];
        if (n % 14 < 2) bad.size = rand() % bad.size;
        bad = Copy(bad);
        if (bad.size) ((u_char *)bad.data)[rand() % bad.size] = rand();
        *(n & 1 ? &scenes : &events) = bad;
        if (Init(Copy(area)) < 0) { rejected++; continue; }
        Steps(3, 0);
        Put(2000, 8000);
        Steps(3, UP);
        for (int i = 1; i < Humans; i++) if (HumanGroup[i][0] == 0x81) LIFE(i) = 0;
        Steps(20, 0);
        Put(-34000, 5000);
        Steps(3, 0);
    }
    events = good[0], scenes = good[1];
    printf("walk: 75 corrupted stories, %d rejected\n", rejected);
}

static int Folded(int angle) { return ((angle + 2048) & 4095) - 2048; }
static int IsDash(int motion) { return motion >= 0x604 && motion <= 0x607; }
/* Where the camera looks, as WalkAngle(): the third row of the matrix */
static int Seen(void) {
    int eye[3];
    const short *view = WalkCamera(eye);
    return ratan2(-view[6], -view[8]);
}

/* Where the player is on the screen, the head and the feet: across, of 160, and down, of 120. The camera must not be left
 * behind, nor be passed by */
static int OnScreen(void) {
    int eye[3], good = 1;
    const short *view = WalkCamera(eye);
    const int *at = WalkPosition();
    for (int up = 300; up <= 1500; up += 1200) {
        double far[3] = {at[0] - eye[0], at[1] - up - eye[1], at[2] - eye[2]}, seen[3];
        for (int k = 0; k < 3; k++) seen[k] = (view[k * 3] * far[0] + view[k * 3 + 1] * far[1] + view[k * 3 + 2] * far[2]) / 4096;
        good &= seen[2] > 300 && abs((int)(seen[0] * 320 / seen[2])) < 160 && (up < 1500 || abs((int)(seen[1] * 320 / seen[2])) < 120);
    }
    return good;
}

/* Holds the stick there from the start: how far it goes, and in *turned how much it turns */
static int Push(int x, int y, int *turned) {
    WalkStick(0, 0);
    Restart();
    Steps(40, 0);
    WalkStick(0, y < 0 ? -128 : 128); /* starts to run */
    Steps(10, y < 0 ? UP : DOWN);
    int angle = WalkAngle();
    unsigned pad = WalkStick(x, y);
    int far = Steps(20, pad);
    *turned = WalkAngle() - angle;
    WalkStick(0, 0);
    return far;
}

/* The stick turns and moves in proportion, and all the way as the D-pad */
static void Analog(void) {
    int turned, last = 0, some, right, left;
    Restart();
    Steps(40, 0);
    Steps(10, UP);
    int digital = Steps(20, UP);
    CHECK(abs(Push(0, -128, &turned) - digital) < 15 && abs(turned) < 3); /* one of 4096 aside rounds the speed another way */
    CHECK(abs(Push(0, -110, &turned) - digital) < 15); /* clamped */
    for (int y = 45; y <= 110; y += 13) { /* the farther the faster */
        some = Push(0, -y, &turned);
        if (some <= last || abs(turned) > 3) printf("stick %d: %d after %d, turned %d\n", y, some, last, turned), exit(1);
        last = some;
    }
    CHECK(abs(last - digital) < 15);
    for (int stick = 0; stick < 2; stick++) { /* from slow to all the way, with the stick or the D-pad */
        Restart();
        Steps(40, 0);
        Steps(10, WalkStick(0, -45));
        WalkStick(0, stick ? -128 : 0);
        some = Steps(20, UP);
        CHECK(abs(some - digital) < 15);
    }
    WalkStick(0, 0);
    CHECK(Push(0, -45, &turned) < digital / 2 && Push(0, 50, &turned) < Push(0, 128, &turned));
    last = 0;
    for (int x = 15; x <= 105; x += 15) { /* the farther to a side the more it turns, across the eighths too */
        Push(x, -100, &right);
        Push(-x, -100, &left);
        CHECK(right > last && abs(left + right) < 40);
        last = right;
    }
    printf("walk: the stick runs from %d to %d\n", Push(0, -45, &turned), digital);
}

/* The stick with nobody locked: to where it points on the screen, whatever way the player looks */
static void Free(void) {
    static const int ways[][2] = {{0, -128}, {90, -90}, {128, 0}, {90, 90}, {0, 128}, {-90, 90}, {-128, 0}, {-90, -90}, {50, -20}, {-30, 45}};
    int worst = 0, seen, angle;
    for (int n = 0; n < sizeof(ways) / sizeof(ways[0]); n++) {
        int x = ways[n][0], y = ways[n][1], fastest = 0, back = 0, off = 0, lost = 0;
        const int *at = WalkPosition();
        WalkStick(0, 0);
        Restart();
        Steps(40, 0);
        at = WalkPosition();
        for (int step = 0; step < 13; step++) { /* before the walls */
            int from[2] = {at[0], at[2]}, wanted = Seen() + ratan2(x, -y);
            angle = WalkAngle();
            Steps(1, WalkStick(x, y));
            if (abs(Folded(WalkAngle() - angle)) > fastest) fastest = abs(Folded(WalkAngle() - angle));
            back |= WalkMotion() == 0x602; /* never like a tank */
            wanted = Folded(ratan2(from[0] - at[0], from[1] - at[2]) - wanted);
            if (step >= 10 && abs(wanted) > abs(off)) off = wanted;
            lost += !OnScreen();
        }
        printf("walk: the stick to %4d %4d: %d of 4096 off, turning %d at most, %d steps out of the screen\n", x, y, off, fastest, lost);
        CHECK(!back && fastest <= 300 && abs(off) < 150 && lost == 0);
        if (abs(off) > worst) worst = abs(off);
    }
    /* once it stops the camera stays, and R puts it behind the player */
    WalkStick(0, 0);
    Restart();
    Steps(40, 0);
    seen = Seen();
    Steps(15, WalkStick(0, 128));
    CHECK(abs(Folded(WalkAngle() - seen)) > 1900);
    Steps(60, WalkStick(0, 0));
    CHECK(abs(Folded(Seen() - seen)) < 150);
    Steps(5, LOOK);
    Steps(60, 0);
    CHECK(abs(Folded(Seen() - WalkAngle())) < 60);
    /* ahead is a straight line: the camera does not make it tremble */
    Restart();
    Steps(40, 0);
    Steps(20, WalkStick(0, -128));
    for (int step = 0; step < 20; step++) {
        angle = WalkAngle();
        Steps(1, WalkStick(0, -128));
        CHECK(abs(Folded(WalkAngle() - angle)) < 12);
    }
    /* from one side to the other through the middle is not two pushes to a side */
    Restart();
    Steps(40, 0);
    Steps(2, WalkStick(128, 0));
    Steps(1, WalkStick(0, 0));
    for (int step = 0; step < 15; step++) {
        Steps(1, WalkStick(-128, 0));
        CHECK(!IsDash(WalkMotion()));
    }
    /* but these are, to any side */
    for (int n = 0; n < 8; n++) {
        int x = ways[n][0], y = ways[n][1], dashed = 0;
        WalkStick(0, 0);
        Restart();
        Steps(40, 0);
        Steps(2, WalkStick(x, y));
        Steps(1, WalkStick(0, 0));
        for (int step = 0; step < 12; step++) Steps(1, WalkStick(x, y)), dashed |= IsDash(WalkMotion());
        CHECK(dashed);
    }
    WalkStick(0, 0);
    printf("walk: at most %d of 4096 off the stick\n", worst);
}

/* L1, R1, L2 and R2 */
static void Shoulders(void) {
    int eye[3], other[3];
    Restart();
    Steps(40, 0);
    short item = ItemCursor;
    Steps(2, NEXT);
    CHECK(ItemCursor != item);
    Steps(2, 0);
    Steps(2, OTHER);
    CHECK(ItemCursor == item);
    DOES(0xb00, 1 << 3, 1 << 3); /* R1 is the circle */
    Restart();
    Steps(40, 0);
    int angle = WalkAngle();
    WalkCamera(eye);
    Steps(20, LOOK | WalkStick(100, 0));
    WalkCamera(other);
    CHECK(WalkAngle() == angle && WalkMotion() == 0x501 && (eye[0] != other[0] || eye[2] != other[2]));
    WalkStick(0, 0);
}

/* A trigger, 0 to 255: it counts as soon as it moves, either way, wherever it is, and not when it only trembles */
static void Triggers(void) {
    Trigger t = {0};
    CHECK(!TriggerDown(&t, 0) && !TriggerDown(&t, 30) && TriggerDown(&t, 45)); /* a sixth of the way */
    for (int at = 45; at < 256; at++) CHECK(TriggerDown(&t, at));
    for (int n = 0; n < 100; n++) CHECK(TriggerDown(&t, n & 1 ? 225 : 255));
    CHECK(!TriggerDown(&t, 210)); /* and not when it is almost out */
    for (int n = 0; n < 100; n++) CHECK(!TriggerDown(&t, n & 1 ? 180 : 210));
    CHECK(TriggerDown(&t, 221)); /* again, without having to let it out */
    CHECK(!TriggerDown(&t, 0) && TriggerDown(&t, 255) && !TriggerDown(&t, 0)); /* all at once, as in an emulator */
    CHECK(TriggerDown(&t, 41) && !TriggerDown(&t, 20) && !TriggerDown(&t, 0)); /* barely touched */
}

/* R, with nobody to lock, looks around as L1 does, from the step in which it is pressed until it is let go of, and the player stays, as with L,
 * which leaves the camera alone. And neither does anything with the hook */
static void Swapped(void) {
    int eye[3], other[3], from[3], item;
    for (int held = 0; held < 3; held++) {
        static const unsigned with[] = {WALK_LOCK, WALK_GUARD, WALK_LOCK | WALK_GUARD};
        Restart();
        Steps(40, 0);
        CHECK(WalkLocked() < 0);
        item = ItemCursor;
        memcpy(from, WalkPosition(), sizeof(from));
        WalkCamera(eye);
        for (int step = 0; step < 20; step++) {
            Steps(1, with[held] | WalkStick(128, 0));
            CHECK(WalkMotion() >> 8 != 4 && ItemCursor == item && WalkLocked() < 0);
        }
        WalkCamera(other);
        int went = abs(WalkPosition()[0] - from[0]) + abs(WalkPosition()[2] - from[2]), seen = abs(eye[0] - other[0]) + abs(eye[2] - other[2]);
        printf("triggers %x: the player goes %d, the camera %d\n", with[held], went, seen);
        CHECK(went < 60 && (with[held] & WALK_LOCK ? seen > 200 : seen < 60));
        WalkStick(0, 0);
        Steps(40, 0);
    }
}

/* L, as L1 of the PS1: the camera answers in the same step, both ways */
static void Looks(void) {
    extern int ViewInfo[];
    int from[6], now[6], steps = 0;
    Restart();
    Steps(60, 0);
    memcpy(from, ViewInfo, sizeof(from));
    Steps(1, 0);
    CHECK(!memcmp(from, ViewInfo, sizeof(from))); /* it was still */
    Steps(1, LOOK | WalkStick(128, 0));
    CHECK(memcmp(from, ViewInfo, sizeof(from)));
    Steps(20, LOOK | WalkStick(128, 0));
    WalkStick(0, 0);
    Steps(1, 0);
    for (; steps < 90; steps++) {
        memcpy(now, ViewInfo, sizeof(now));
        Steps(1, 0);
        if (abs(now[0] - from[0]) + abs(now[2] - from[2]) < 100) break;
    }
    printf("walk: the camera is back %d steps after letting go\n", steps);
    CHECK(steps < 20);
}

/* The camera goes behind the player when it is told to, once, and nobody else moves */
static void Centres(void) {
    extern int ViewInfo[];
    int off[3];
    Restart();
    Steps(40, 0);
    for (int step = 0; step < 6; step++) Steps(1, WalkStick(0, 127)); /* towards the camera */
    WalkStick(0, 0);
    Steps(20, 0);
    for (int n = 0; n < 3; n++) {
        off[n] = abs(((int)rint(atan2(ViewInfo[0] - ViewInfo[3], ViewInfo[2] - ViewInfo[5]) / TURN) - WalkAngle() + 6144) % 4096 - 2048);
        int angle = WalkAngle();
        if (n < 2) Steps(15, n ? WALK_CENTER : 0);
        CHECK(WalkAngle() == angle);
    }
    printf("walk: the camera is %d, %d and, centred, %d from the back of the player\n", off[0], off[1], off[2]);
    CHECK(off[1] > 600 && off[2] < 60);
}

/* The bars of life and the sign of alert are not seen through, with either control */
static void Hud(void) {
    int signs = 0, bars = 0, enemies = 0;
    int fighters[5], found = 0;
    Restart();
    for (int i = 1; i < Humans && found < 5; i++)
        if (LIFE(i) >= 0 && (HumanGroup[i][0] & 0xF0) != 0x90) fighters[found++] = i;
    CHECK(found == 5);
    for (WalkTank = 0; WalkTank < 2; WalkTank++) {
        Restart();
        for (int step = 0; step < 300; step++) {
            int count, solid = 0;
            if (step % 60 == 0) Meet(fighters[step / 60], ANGLE(fighters[step / 60]) + 2048, 2000);
            if (step % 60 == 30) Meet(fighters[step / 60], WalkAngle() + 2048, 900); /* and hits it */
            LIFE(0) = 30000;
            Steps(1, step % 10 == 0 ? SQUARE : 0);
            const WalkPacket *packet = WalkPackets(&count);
            for (; count--; packet++) {
                int clut = packet->words[2] >> 16, x = (clut & 63) * 16, y = clut >> 6, through = packet->words[0] >> 25 & 1;
                if (packet->length != 9) continue;
                if (x == 352 && (y == 480 || y == 481)) { CHECK(!through); bars++; }
                if (x == 320 && (y == 498 || y == 499)) { CHECK(!through); enemies++; }
                if (x == 352 && y >= 483 && y <= 486) { CHECK(through && solid == y + 2); signs++; } /* over its light, so before it */
                solid = x == 368 ? y : 0;
                if (x == 368) CHECK(!through);
            }
        }
    }
    WalkTank = 0;
    printf("walk: the bars %d times, those of enemies %d and the sign %d\n", bars, enemies, signs);
    CHECK(bars == 2 * 2 * 300 && enemies > 0 && signs > 0);
}

/* R and A, with the stick at rest: a dash backwards, one for each A, without turning round */
static void Backwards(void) {
    for (int n = 2; n < 12; n += 4) {
        int down = 0, running = n >= 8, dashes = 0, last = 0, facing = 0, from[2], far = 0, off = 0, steps = 0;
        unsigned trigger = WALK_LOCK, stick;
        const int *at;
        WalkTank = n >> 2 & 1;
        WalkStick(0, 0);
        Restart();
        Steps(40, 0);
        if (running) Steps(8, WalkStick(0, 128)); /* towards the camera */
        stick = WalkStick(0, down ? 128 : 0);
        facing = WalkAngle();
        for (int step = 0; step < 60; step++) {
            Steps(1, stick | trigger | CROSS);
            at = WalkPosition();
            CHECK(WalkMotion() >> 8 != 9);
            int dash = WalkMotion() == 0x604;
            CHECK(dash || !IsDash(WalkMotion()));
            if (dash && !last) dashes++, from[0] = at[0], from[1] = at[2], facing = running ? WalkAngle() : facing;
            if (dash && dashes == 1 && steps++ < 16) { /* then there is a wall */
                far = sqrt((double)(at[0] - from[0]) * (at[0] - from[0]) + (double)(at[2] - from[1]) * (at[2] - from[1]));
                if (far > 300) off = Folded(ratan2(at[0] - from[0], at[2] - from[1]) - facing);
                CHECK(abs(Folded(WalkAngle() - facing)) < 40);
            }
            last = dash;
        }
        printf("walk: backwards %s%s%s%s: %d far, %d of 4096 off\n", n & 2 ? "R" : "L", down ? ", stick down" : "", running ? ", running" : "", WalkTank ? ", tank" : "", far, off);
        CHECK(dashes == 1 && far > 800 && abs(off) < 60);
    }
    WalkTank = 0;
    WalkStick(0, 0);
}

enum { WALLED = 0x400, PUSHED = 0x8000 }; /* in the attributes */

static void TwoJumps(void);

/* R, the stick down and A: one jump backwards for each A, without turning round, whether standing or on the way, and no dash */
static void Leaps(void) {
    for (int n = 0; n < 8; n++) {
        int running = n & 1, held = n >> 1 & 1, leaps = 0, last = 0, facing = 0, from[2] = {0}, far = 0, off = 0, high = 0, steps = 0, walled = 0;
        const int *at;
        if (running && held) continue; /* it gets to a wall before */
        WalkTank = n >> 2;
        WalkStick(0, 0);
        Restart();
        Steps(40, 0);
        if (running) Steps(8, WalkStick(0, 128));
        if (held) Steps(12, WalkStick(0, 128) | WALK_LOCK); /* R before, for long */
        for (int step = 0; step < 50; step++) {
            Steps(1, WalkStick(0, 128) | WALK_LOCK | CROSS);
            at = WalkPosition();
            CHECK(!IsDash(WalkMotion()) && (WalkMotion() >> 8 != 9 || WalkMotion() == 0x903)); /* nor against a wall: that is another A */
            if (WalkMotion() == 0x903 && !last) leaps++, from[0] = at[0], from[1] = at[2], facing = WalkAngle();
            last = WalkMotion() == 0x903;
            if (at[1] < high) high = at[1];
            walled |= last && (HumanGroup[0][2] & WALLED) != 0;
            if (last && leaps == 1 && !walled) steps++, far = sqrt((double)(at[0] - from[0]) * (at[0] - from[0]) + (double)(at[2] - from[1]) * (at[2] - from[1]));
            if (last && far > 300 && !walled) off = Folded(ratan2(at[0] - from[0], at[2] - from[1]) - facing);
        }
        printf("walk: jumps backwards%s%s%s: %d far in %d steps, %d high, %d of 4096 off%s\n", running ? ", running" : "", held ? ", R held" : "", WalkTank ? ", tank" : "", far, steps, -high, off, walled ? ", and a wall" : "");
        CHECK(leaps == 1 && far > 300 && high < -500 && abs(off) < 60);
        Steps(3, 0);
        for (leaps = 0; leaps < 60 && WalkMotion() != 0x903; leaps++) Steps(1, WalkStick(0, 128) | WALK_LOCK | (leaps & 1) * CROSS);
        CHECK(leaps < 40); /* and another A, another jump */
    }
    WalkTank = 0;
    WalkStick(0, 0);
}

/* R with the stick and A, and Y */
static void Gestures(void) {
    /* the eight points and some in between, and the dash of the game that is nearest */
    static const struct { int x, y, motion; } ways[] = {
        {0, -128, 0x607}, {90, -90, 0x607}, {128, 0, 0x605}, {90, 90, 0x604}, {0, 128, 0x604}, {-90, 90, 0x604}, {-128, 0, 0x606},
        {-90, -90, 0x607}, {100, -40, 0x605}, {-40, 100, 0x604}, {-120, -30, 0x606}, {40, -110, 0x607}};
    enum { WAYS = sizeof(ways) / sizeof(ways[0]) };
    for (int n = 0; n < 2 * WAYS; n++) {
        int x = ways[n % WAYS].x, y = ways[n % WAYS].y, moving = n >= WAYS, motion = ways[n % WAYS].motion;
        int dashes = 0, last = 0, from[2] = {0}, to[2] = {0}, yaw = 0, steps = 0;
        if (y > abs(x)) continue; /* a jump: see Leaps() */
        Restart();
        Steps(40, 0);
        if (moving) Steps(8, WalkStick(x, y)), motion = y > abs(x) ? 0x604 : 0x607; /* it already looks there; back, it faces the other way */
        for (int step = 0; step < (moving ? 3 : 20); step++) { /* L and the stick alone are not a dash */
            Steps(1, WalkStick(x, y) | WALK_LOCK);
            CHECK(!IsDash(WalkMotion()));
        }
        CHECK(WalkLocked() < 0);
        if (!moving) Restart(), Steps(40, 0);
        const int *at = WalkPosition();
        for (int step = 0; step < 90; step++) { /* A held is only one */
            if (step == 0) yaw = Seen();
            Steps(1, WalkStick(x, y) | WALK_LOCK | CROSS);
            CHECK(WalkMotion() >> 8 != 9);
            if (WalkMotion() == motion && last != motion) dashes++, from[0] = at[0], from[1] = at[2];
            if (WalkMotion() == motion && dashes == 1 && steps < 10) /* before the walls */ to[0] = at[0], to[1] = at[2], steps++;
            last = WalkMotion();
        }
        if (dashes != 1) printf("way %d: %d dashes, motion %x\n", n, dashes, last), exit(1);
        int far = sqrt((double)(to[0] - from[0]) * (to[0] - from[0]) + (double)(to[1] - from[1]) * (to[1] - from[1]));
        int off = Folded(ratan2(from[0] - to[0], from[1] - to[1]) - yaw - ratan2(x, -y));
        printf("walk: dash to %4d %4d%s: %x, %d in %d steps, %d of 4096 off\n", x, y, moving ? " running" : "", motion, far, steps, off);
        CHECK(far > 400 || moving);
        if (!moving) CHECK(abs(off) < 60); /* running, there can be a wall */
        Steps(3, WalkStick(x, y) | WALK_LOCK); /* another A, with all the rest held */
        for (dashes = last = 0; dashes < 60 && !last; dashes++) {
            Steps(1, WalkStick(x, y) | WALK_LOCK | CROSS);
            last = IsDash(WalkMotion());
        }
        CHECK(last && dashes < 8);
        if (n == 0) { /* A trembling while it goes is still one */
            for (dashes = 0, last = 1; dashes < 8; dashes++) Steps(1, WalkStick(x, y) | WALK_LOCK | (dashes & 1 ? CROSS : 0));
            CHECK(IsDash(WalkMotion()));
            for (dashes = 0; dashes < 60; dashes++) {
                int before = IsDash(WalkMotion());
                Steps(1, WalkStick(x, y) | WALK_LOCK | CROSS);
                CHECK(before || !IsDash(WalkMotion()));
            }
        }
    }
    WalkStick(0, 0);
    Backwards();
    Leaps();
    TwoJumps();
    DOES(0x900, 0, CROSS, 0, 0, 0); /* and A alone jumps */
    DOES(0x902, UP, UP, UP | CROSS); /* and without L */
    DOES(0x605, 0, RIGHT | WALK_LOCK | CROSS, 0); /* the D-pad would do too; and once pressed it goes on by itself */
    Restart(); /* in the air A is that of always */
    Steps(40, 0);
    Steps(2, CROSS);
    Steps(3, 0);
    CHECK(WalkMotion() >> 8 == 9);
    for (int step = 0; step < 8; step++) {
        Steps(1, WalkStick(128, 0) | WALK_LOCK | (step & 1 ? CROSS : 0));
        CHECK(!IsDash(WalkMotion()));
    }
    for (int n = 0; n < WAYS; n++) { /* crouching it rolls, to any side too */
        int rolled = 0, from[2], yaw;
        const int *at = WalkPosition();
        WalkStick(0, 0);
        Restart();
        Steps(40, 0);
        Steps(10, CIRCLE);
        at = WalkPosition();
        yaw = Seen() + ratan2(ways[n].x, -ways[n].y);
        for (int step = 0; step < 20 && rolled < 6; step++) {
            Steps(1, CIRCLE | WalkStick(ways[n].x, ways[n].y) | WALK_LOCK | CROSS);
            if (WalkMotion() < 0xb05 || WalkMotion() > 0xb08) continue;
            if (rolled++ == 0) from[0] = at[0], from[1] = at[2];
        }
        CHECK(rolled == 6 && abs(Folded(ratan2(from[0] - at[0], from[1] - at[2]) - yaw)) < 200);
    }
    Restart(); /* the stick twice and X: the lunge */
    Steps(40, 0);
    Steps(2, WalkStick(0, -128));
    Steps(2, WalkStick(0, 0));
    Steps(1, WalkStick(0, -128) | SQUARE);
    for (int step = 0; step < 8 && WalkMotion() != 0x70d; step++) Steps(1, WalkStick(0, -128));
    CHECK(WalkMotion() == 0x70d);
    WalkStick(0, 0);
}

/* Puts the player, looking at it, before the enemy, and presses R and keeps it so. Returns if it is the one that is locked */
static int LockOn(int i, int distance) {
    WalkStick(0, 0);
    Restart();
    Meet(i, ANGLE(i) + 2048, distance);
    GameClock = 29; /* the next time that those around wake up */
    Steps(1, 0);
    Meet(i, ANGLE(i) + 2048, distance); /* behind it */
    ANGLE(0) = ANGLE(i) + 400;     /* and it is a little to a side */
    LIFE(0) = 30000;
    locking = WALK_LOCK;
    Steps(1, 0);
    return WalkLocked() == i;
}
#define AT(human) (*(int **)((char *)HumanGroup[human] + 0x38))
static int Away(int i) {
    double x = AT(0)[0] - AT(i)[0], z = AT(0)[2] - AT(i)[2];
    return sqrt(x * x + z * z);
}
static int BearingTo(int i) { return ratan2(AT(0)[0] - AT(i)[0], AT(0)[2] - AT(i)[2]); }

/* What R does: it locks while it is held, and lets go in the step that it is released, whatever else is pressed */
static void Toggle(int i) {
    static const unsigned with[] = {0, CROSS, CIRCLE, LOOK};
    for (int n = 0; n < 4; n++) {
        CHECK(LockOn(i, 2500));
        Steps(20, 0);
        Steps(6, with[n]);
        CHECK(WalkLocked() == i);
    }
    int angle, eye[3], other[3]; /* and with L the stick looks around: the player stays, and the same one is still locked after it */
    CHECK(LockOn(i, 2500));
    Steps(20, 0);
    angle = WalkAngle();
    WalkCamera(eye);
    int from[2] = {AT(0)[0], AT(0)[2]};
    Steps(20, LOOK | WalkStick(128, 0));
    WalkCamera(other);
    CHECK(WalkLocked() == i && abs(eye[0] - other[0]) + abs(eye[2] - other[2]) > 200);
    CHECK((HumanGroup[0][2] & 0x8600) || abs(AT(0)[0] - from[0]) + abs(AT(0)[2] - from[1]) < 60);
    Steps(15, WalkStick(0, 0));
    CHECK(WalkLocked() == i && abs(Folded(Seen() - BearingTo(i))) < 400);
    for (int tank = 0; tank < 2; tank++) for (int side = 0; side < 8; side++) { /* and then the stick is that of always */
        WalkTank = tank;
        CHECK(LockOn(i, 2500));
        Steps(12, WalkStick(rint(128 * sin(side * 512 * TURN)), rint(-128 * cos(side * 512 * TURN))));
        locking = 0;
        WalkStick(0, 0);
        Steps(1, 0);
        CHECK(WalkLocked() < 0);
        int from[2] = {AT(0)[0], AT(0)[2]};
        Steps(1, 0), Steps(1, 0);
        int slid = abs(AT(0)[0] - from[0]) + abs(AT(0)[2] - from[1]);
        if (HumanGroup[0][1] == 5 && !(HumanGroup[0][2] & 0x8600)) CHECK(slid == 0 && WalkMotion() == 0x501);
        angle = WalkAngle();
        Steps(4, WalkStick(0, 128));
        if (tank && HumanGroup[0][1] == 6) CHECK(WalkMotion() == 0x602); /* steps back, as the PS1 */
        CHECK(!IsDash(WalkMotion()));
        WalkStick(0, 0);
    }
    WalkTank = 0;
    Restart();
    Steps(2, WALK_LOCK | LOOK); /* with nobody locked it goes first; and R, still held after it, is not pressed again */
    Steps(5, WALK_LOCK);
    CHECK(WalkLocked() < 0);
    CHECK(LockOn(i, 2500)); /* too far */
    Steps(2, 0);
    AT(0)[0] += AT(0)[0] > AT(i)[0] ? 9000 : -9000;
    memcpy((char *)HumanGroup[0] + 0x48, AT(0), 12);
    Steps(1, 0);
    CHECK(WalkLocked() < 0);
    /* out of sight: under the floor, for three */
    CHECK(LockOn(i, 2500));
    int steps = 0, height = AT(i)[1], x = AT(i)[0], z = AT(i)[2];
    for (; steps < 120 && WalkLocked() == i; steps++) AT(i)[0] = x, AT(i)[1] = height + 2900, AT(i)[2] = z, Steps(1, 0);
    printf("walk: lets go of who is hidden after %d steps\n", steps);
    CHECK(steps >= 85 && steps <= 95); /* near, for three */
}

/* What the player did in each step, from the camera that the stick was seen with */
typedef struct { int speed, to, facing, motion; } Did;
static unsigned Point(double eighth, int tilt) { return WalkStick(rint(tilt * sin(eighth * 512 * TURN)), rint(-tilt * cos(eighth * 512 * TURN))); }
static Did Do(unsigned pad) {
    int from[2] = {AT(0)[0], AT(0)[2]}, seen = Seen();
    LIFE(0) = 30000;
    Steps(1, pad);
    int x = from[0] - AT(0)[0], z = from[1] - AT(0)[2];
    return (Did){sqrt((double)x * x + (double)z * z), Folded(ratan2(x, z) - seen), Folded(WalkAngle() - seen), WalkMotion()};
}

/* Against the walls, from four places and to 16 sides: the player never stays still with the
 * stick to another side than where it looks, and goes on along them; and turning the stick away it leaves at once */
static void Walls(void) {
    static const int places[4][2] = {{0, 0}, {2000, 8000}, {-34000, 5000}, {-15000, -20000}};
    int runs = 0, steps = 1, along = 0, off = 0, stuck = 0, slow = 0, far = 0;
    for (int n = 0; n < 64; n++) {
        int touched = 0, still = 0;
        WalkStick(0, 0);
        Restart();
        if (n / 16) Put(places[n / 16][0], places[n / 16][1]);
        Steps(20, 0);
        for (int step = 0; step < 150 && touched < 40; step++) {
            Did did = Do(Point(n % 16 / 2., 128));
            if (!touched && !(HumanGroup[0][2] & 0x400)) continue;
            if (WalkMotion() != 0x600 || HumanGroup[0][2] & 0x200) continue; /* climbing, hit, or pushed by somebody */
            int aside = abs(Folded(did.facing - (int)ratan2(rint(128 * sin(n % 16 * 256 * TURN)), rint(128 * cos(n % 16 * 256 * TURN)))));
            touched++, steps++, along += did.speed, off += aside;
            still = did.speed < 15 && aside > 400 ? still + 1 : 0;
            if (still > stuck) stuck = still;
        }
        if (touched < 20 || WalkMotion() != 0x600) continue;
        runs++;
        int from[2] = {AT(0)[0], AT(0)[2]};
        for (int step = 0; step < 12; step++) Do(Point(n % 16 / 2. + 4, 128)); /* the other way */
        int x = AT(0)[0] - from[0], z = AT(0)[2] - from[1], left = sqrt((double)x * x + (double)z * z);
        slow += left < 400;
        far += left;
    }
    WalkStick(0, 0);
    printf("walk: %d walls: %d in a step, looking %d of 4096 off the stick, %d steps stuck at most; leaves %d in 12 steps, %d slowly\n",
           runs, along / steps, off / steps, stuck, far / (runs + !runs), slow);
    CHECK(runs > 40 && along / steps > 50 && off / steps < 300 && stuck < 10 && slow <= runs / 10);
}

/* With somebody locked, who is held still */
static int held[3];
/* A step: how much nearer to the enemy, and around it to the right */
typedef struct { double nearer, around; int off, far; } Around;
static Around Circle(int i, unsigned pad) {
    int from[2] = {AT(0)[0], AT(0)[2]}, bearing = BearingTo(i);
    LIFE(0) = 30000;
    Steps(1, pad);
    AT(i)[0] = held[0], AT(i)[1] = held[1], AT(i)[2] = held[2];
    double x = AT(0)[0] - from[0], z = AT(0)[2] - from[1], s = sin(bearing * TURN), c = cos(bearing * TURN);
    return (Around){-(x * s + z * c), -(x * c - z * s), Folded(WalkAngle() - BearingTo(i)), Away(i)};
}
/* Locked, looking at it and with the camera already behind */
static int Ready(int i, int distance) {
    int good = LockOn(i, distance);
    memcpy(held, AT(i), sizeof(held));
    for (int step = 0; step < 25 && good; step++) Circle(i, 0), good = WalkLocked() == i && HumanGroup[0][1] == 5;
    return good && abs(Away(i) - distance) < 60;
}
static int Clear(int i) { return WalkLocked() == i && (HumanGroup[0][2] & (WALLED | PUSHED)) == 0 && HumanGroup[0][1] != 16 && HumanGroup[0][1] != 3; }

/* To the 8 sides at three tilts, and from each side to each other */
enum { SIDES = 24, DUELS = SIDES + 64 + 8 + 1 };
static int Duels(int i, char *done) {
    int left = 0;
    for (int n = 0; n < DUELS; n++) {
        if (done[n]) continue;
        left++;
        int side = n < SIDES ? n & 7 : (n - SIDES & 63) >> 3, then = n < SIDES ? side : n & 7, tilt = n < SIDES ? (int[]){42, 75, 128}[n >> 3] : 128;
        if (n >= DUELS - 1) { /* let go of the stick */
            int steps = 0;
            if (!Ready(i, 3000)) continue;
            for (int step = 0; step < 10; step++) Circle(i, Point(0, 128));
            if (!Clear(i)) continue;
            for (Around now = {1}; fabs(now.nearer) + fabs(now.around) > 0 && steps < 30; steps++) now = Circle(i, Point(0, 0));
            printf("duel: stops in %d steps\n", steps - 1);
            CHECK(steps - 1 == 0);
            done[n] = 1, left--;
            continue;
        }
        if (n >= SIDES + 64) { /* the dash, with the stick held after it */
            int dashes = 0, last = 0, out = 0, worst = 0, good = Ready(i, 3000), from[2] = {AT(0)[0], AT(0)[2]}, bearing = BearingTo(i), to = 0;
            for (int step = 0; step < 60 && out < 8 && good; step++) {
                Around now = Circle(i, Point(then, then == 4 && step < 3 ? 0 /* down it is a jump */ : 128) | (step >= 1 ? WALK_LOCK | CROSS : 0));
                int dash = IsDash(WalkMotion());
                if (dash && !last) dashes++;
                if (dash) to = Folded(ratan2(from[0] - AT(0)[0], from[1] - AT(0)[2]) - bearing - then * 512);
                last = dash;
                if (dashes && !dash) out++;
                if (out >= 3 && abs(now.off) > worst) worst = abs(now.off);
                good &= Clear(i);
            }
            if (!good) continue;
            printf("duel: dash to %d, %d of 4096 off, and %d off the enemy after it\n", then, abs(to), worst);
            CHECK(dashes == 1 && out == 8 && abs(to) < 250 && worst < 40);
            done[n] = 1, left--;
            continue;
        }
        int count = n < SIDES ? 40 : 34, good = Ready(i, side >= 3 && side <= 5 ? 1500 : 3000), slow = 0, turned = 0, off = 0, start = Away(i), nearest = 9999, was = 0, jerk = 0;
        double near = 0, around = 0, speed = 0;
        for (int step = 0; step < count && good; step++) {
            Around now = Circle(i, Point(step < 14 ? side : then, tilt));
            good &= Clear(i) && (WalkMotion() >> 8 == 6 || WalkMotion() >> 8 == 5);
            if (n >= SIDES && step == 13) start = now.far;
            if (n >= SIDES && step >= 14) {
                double want = then * 512 * TURN, on = now.nearer * cos(want) + now.around * sin(want);
                if (!turned && on > 15) turned = step - 13;
            }
            if (step >= count - 12) near += now.nearer / 12, around += now.around / 12, speed += sqrt(now.nearer * now.nearer + now.around * now.around) / 12, off += abs(now.off) / 12;
            if (now.far < nearest) nearest = now.far;
            if (step && abs(Folded(now.off - was)) > jerk) jerk = abs(Folded(now.off - was));
            was = now.off;
        }
        if (!good) continue;
        if (n < SIDES) printf("duel: side %d tilt %d: %d nearer and %d around in a step, %d off, from %d to %d, nearest %d, turns %d at most\n", side, tilt, (int)near, (int)around, off, start, Away(i), nearest, jerk);
        else if (turned > 12 || nearest < 800) printf("duel: from %d to %d: %d steps, nearest %d\n", side, then, turned, nearest);
        CHECK(nearest > 800);
        if (n < SIDES) {
            CHECK(off < 60); /* face to face */
            CHECK(jerk <= 700);
            CHECK(side == 0 || side == 4 ? fabs(around) < 8 : (side < 4) == (around > 10));
            if (side == 2 || side == 6) CHECK(abs(Away(i) - start) < start / 20);
            if (side >= 3 && side <= 5) CHECK(near < -10);
            if (side == 4) CHECK(WalkMotion() == 0x602); /* steps back, and parries */
        } else CHECK(turned > 0 && turned <= 5);
        done[n] = 1, left--;
    }
    return left;
}

/* The stick held ahead and to a side for long: near the enemy it goes around, whole turns, neither through it nor away */
static void Rounds(int i) {
    for (int side = 1; side < 8; side += 6) {
        double around = 0;
        int nearest = 9999, farthest = 0, steps = 0, calm = 0;
        CHECK(Ready(i, 1500));
        for (; steps < 240 && WalkLocked() == i; steps++) {
            Around now = Circle(i, Point(side, 128));
            around += now.around;
            calm = WalkMotion() >> 8 == 6 && !(HumanGroup[0][2] & PUSHED) ? calm + 1 : 0; /* a blow throws it back, and a lunge goes through it */
            if (calm > 40 && now.far > farthest) farthest = now.far;
            if (calm > 10 && now.far < nearest) nearest = now.far;
        }
        printf("duel: ahead and to side %d: %d around in %d steps, from %d to %d away\n", side, (int)around, steps, nearest, farthest);
        CHECK(steps == 240 && fabs(around) > 5000 && nearest > 750 && farthest < 1700);
    }
    /* after a dash away it goes around from there, instead of coming back to where it was */
    int dashed = 0, from = 0, after = 0;
    CHECK(Ready(i, 1500));
    for (int step = 0; step < 15; step++) Circle(i, Point(2, 128));
    for (int step = 0; step < 90 && after < 20; step++) {
        Around now = Circle(i, dashed ? Point(2, 128) : Point(4, 0) | WALK_LOCK | CROSS);
        dashed |= IsDash(WalkMotion());
        if (!dashed || IsDash(WalkMotion())) continue;
        if (after++ == 1) from = now.far;
    }
    printf("duel: after a dash away, goes around at %d and then %d\n", from, Away(i));
    CHECK(after == 20 && from > 1800 && (abs(Away(i) - from) < 120 || WalkMotion() >> 8 == 3)); /* there can be water */
    /* the enemy comes all the way: to a side the player gets out, instead of being pushed into it */
    int out = 0;
    CHECK(Ready(i, 1500));
    held[0] = AT(0)[0] - rsin(BearingTo(i)) * 420 / 4096, held[2] = AT(0)[2] - rcos(BearingTo(i)) * 420 / 4096;
    memcpy(AT(i), held, sizeof(held));
    while (out < 60 && Circle(i, Point(2, 128)).far < 850) out++;
    printf("duel: gets out of its body in %d steps\n", out);
    CHECK(out < 30 && WalkLocked() == i);
}

/* R and A with the stick at rest and somebody locked: always one dash away from that one, whatever the legs were doing before; and
 * in the middle of a parry it waits for it to end */
static void Retreats(int i) {
    for (int n = 0; n < 10; n++) {
        int dashes = 0, last = 0, from, steps = 0;
        CHECK(Ready(i, 1500));
        if (n < 8) for (int step = 0; step < 7 + n; step++) Circle(i, Point(n, 128));
        from = Away(i);
        if (n == 9) { /* who is locked turns around it */
            for (int step = 0; step < 10; step++) held[0] = AT(0)[0] - rsin(BearingTo(i) + 25) * 1500 / 4096, held[2] = AT(0)[2] - rcos(BearingTo(i) + 25) * 1500 / 4096, Circle(i, 0);
            from = Away(i);
        }
        for (int step = 0; step < 30; step++) {
            Around now = Circle(i, Point(0, 0) | (step < 3 ? CROSS : 0));
            int dash = WalkMotion() == 0x604;
            if (!Clear(i)) break; /* a wall */
            CHECK(WalkMotion() >> 8 != 9 && (dash || !IsDash(WalkMotion())) && abs(now.off) < 80);
            dashes += dash && !last, last = dash, steps += dash;
        }
        if (!Clear(i)) continue;
        printf("duel: R and A %d: from %d to %d away in %d steps\n", n, from, Away(i), steps);
        CHECK(dashes == 1 && Away(i) > from + 700);
    }
    int parries = 0, away = 0, blows = 0, jumps = 0;
    srand(1); /* the enemies act by chance: always the same, whatever was tried before */
    for (int kind = 0; kind < 2; kind++) for (int n = 1; n < Humans; n++) {
        Restart();
        if (LIFE(n) < 0 || (HumanGroup[n][0] & 0xF0) >= 0x90 || !LockOn(n, 1500)) continue;
        for (int step = 0; step < 300 && WalkLocked() == n; step++) {
            LIFE(0) = 30000;
            if (kind) ANGLE(0) = BearingTo(n) + 2048; /* it can not parry: it is hit */
            if (!kind && step % 40 == 0) Meet(n, ANGLE(n), 1200); /* it would go too far away */
            Steps(1, kind ? WalkStick(0, 0) : Point(4, 45));
            if (kind ? WalkMotion() >> 8 != 0x10 : WalkMotion() != 0x500) continue;
            kind ? blows++ : parries++;
            int dashed = 0;
            WalkStick(0, 0);
            for (int wait = 0; wait < (kind ? 60 : 32); wait++) {
                Steps(1, wait < 2 || kind ? CROSS : 0);
                dashed |= WalkMotion() == 0x604, jumps += WalkMotion() >> 8 == 9;
            }
            away += dashed;
            break;
        }
    }
    printf("duel: after %d parries and %d blows, %d dashes away, %d steps jumping\n", parries, blows, away, jumps);
    CHECK(parries > 2 && blows > 2 && away >= parries + blows - 2 && jumps == 0);
}

/* X in the middle of a dash */
static void Cancels(int i) {
    for (int side = 2; side < 8; side += 2) {
        int dash = 0, struck = -1, off = 9999;
        CHECK(Ready(i, 1500));
        for (int step = 0; step < 60 && struck < 0; step++) {
            Around now = Circle(i, Point(side, side == 4 ? 0 /* down it is a jump */ : 128) | (step == 1 ? WALK_LOCK | CROSS : 0) | (dash == 2 ? SQUARE : 0));
            dash += IsDash(WalkMotion());
            if (WalkMotion() >> 8 == 7) struck = dash, off = abs(now.off);
        }
        printf("duel: a blow after %d steps of the dash to %d, %d off the enemy\n", struck, side, off);
        CHECK(struck >= 4 && struck <= 9 && off < 60);
    }
}

/* Turning on the spot after who is locked the legs move; and they stop when that one does. Returns 0 if a wall hides that one */
static int Pivots(int i) {
    for (int n = 0; n < 3; n++) {
        const void *matrix;
        int speed = (int[]){5, 25, -25}[n], still = 0, run = 0, after = 0, turned = 0, angle;
        short before[14][9];
        unsigned hidden;
        if (!Ready(i, 2000)) return 0;
        memset(before, 0, sizeof(before));
        for (int step = 0; step < 100; step++) {
            int bearing = BearingTo(i) + (step < 60) * speed, moved = 0;
            held[0] = AT(0)[0] - rsin(bearing) * 2000 / 4096, held[2] = AT(0)[2] - rcos(bearing) * 2000 / 4096;
            memcpy(AT(i), held, sizeof(held));
            angle = WalkAngle();
            Circle(i, 0);
            if (WalkLocked() != i) return 0;
            CHECK(!IsDash(WalkMotion()));
            if (step >= 80) turned += abs(Folded(WalkAngle() - angle));
            CHECK(WalkCharacter(0, &hidden));
            for (int piece = 8; piece < 14; piece++) { /* the legs */
                matrix = WalkMatrix(piece);
                moved |= memcmp(before[piece], matrix, 18) != 0;
                memcpy(before[piece], matrix, 18);
            }
            if (step >= 10 && step < 60) run = moved ? 0 : run + 1, still = run > still ? run : still;
            if (step >= 80) after += moved;
        }
        printf("duel: turns %d in a step: the legs still %d steps in a row at most, and moving %d of 20 after it, motion %x\n", speed, still, after, WalkMotion());
        CHECK(still < 3 && turned < 20 && WalkMotion() == 0x501);
    }
    return 1;
}

/* However fast X is pressed, and to any side, no blow goes on to the next one before it sounds */
static void Chains(int i) {
    int chained = 0;
    for (int every = 2; every <= 10; every++) for (int side = 0; side < 8; side += 2) {
        int last = 0, heard = 0;
        CHECK(Ready(i, 1500));
        for (int step = 0; step < 100 && WalkLocked() == i; step++) {
            int before = played[0x52]; /* the sword of the player */
            LIFE(i) = 30000;
            Circle(i, Point(side, 128) | WALK_LOCK | (step % every < (every + 1) / 2 ? SQUARE : 0));
            int now = WalkMotion();
            if (now != last) {
                if (last >> 8 == 7 && now >> 8 == 7 && last != 0x70f) { /* that one goes on when it lands */
                    if (!heard) printf("duel: %x goes on to %x without a sound\n", last, now), exit(1);
                    chained++;
                }
                heard = 0;
            }
            heard += played[0x52] - before;
            last = now;
        }
    }
    printf("duel: %d blows after another, and all sound\n", chained);
    CHECK(!character || chained > 5); /* only Ayame has a second one to the sides */
}

/* X while going around is a blow to who is locked, and it reaches */
static void Strikes(int i) {
    int struck = 0, hurt = 0;
    srand(1); /* how the enemy moves: 6 to 8 of them, by the luck */
    for (int n = 0; n < 8; n++) {
        CHECK(Ready(i, 1500));
        for (int step = 0; step < 50; step++) Circle(i, Point(n & 1 ? 1 : 7, 128));
        int life = LIFE(i), off = 9999, blow = 0;
        for (int step = 0; step < 40; step++) {
            Around now = Circle(i, Point(n & 1 ? 1 : 7, 128) | (step == 0 ? SQUARE : 0));
            if (WalkMotion() >> 8 == 7 && ++blow == 4) off = abs(now.off); /* then their bodies can push it aside */
        }
        struck += blow >= 4;
        CHECK(blow < 4 || off < 150);
        hurt += LIFE(i) < life;
    }
    printf("duel: %d blows of 8, %d hurt\n", struck, hurt);
    CHECK(struck >= 6 && hurt >= 2);
}

/* Against the walls, with somebody locked. It is put 1500 ahead, and the stick goes to each side: who is locked and seen is not lost, the
 * player does not shake, and goes on wherever there is room; and away from the wall it leaves at once */
static void Corners(void) {
    static const int places[4][2] = {{0, 0}, {2000, 8000}, {-34000, 5000}, {-15000, -20000}};
    int runs = 0, lost = 0, still = 0, steps = 0, along = 0, worst = 9999, slow = 0, shakes = 0, locks = 0, hits = 0;
    for (int n = 0; n < 4 * 8 * 8; n++) {
        int who = 1, touched = 0, last[2] = {0}, side = n & 7, back = 0;
        WalkStick(0, 0);
        Restart();
        if (n / 64) Put(places[n / 64][0], places[n / 64][1]);
        Steps(10, 0);
        while (LIFE(who) < 0 || (HumanGroup[who][0] & 0xF0) == 0x90) who++;
        ANGLE(0) = (n >> 3 & 7) * 512;
        held[0] = AT(0)[0] - rsin(ANGLE(0)) * 1500 / 4096, held[1] = AT(0)[1], held[2] = AT(0)[2] - rcos(ANGLE(0)) * 1500 / 4096;
        memcpy(AT(who), held, sizeof(held));
        GameClock = 29; /* it wakes up */
        Steps(1, 0);
        memcpy(AT(who), held, sizeof(held));
        locking = WALK_LOCK;
        Steps(2, 0);
        if (WalkLocked() < 0) continue;
        locks++;
        who = WalkLocked();
        memcpy(held, AT(who), sizeof(held));
        for (int step = 0; step < 150 && touched < 40; step++) {
            int from[2] = {AT(0)[0], AT(0)[2]};
            Around now = Circle(who, Point(side, 128));
            if (WalkLocked() != who) { lost += now.far < 3000 && LIFE(who) > 0; /* the others can kill it */ break; }
            if (!touched && !(HumanGroup[0][2] & WALLED)) continue;
            if (WalkMotion() >> 8 != 6 || HumanGroup[0][2] & PUSHED) continue;
            int x = AT(0)[0] - from[0], z = AT(0)[2] - from[1];
            touched++, steps++, along += sqrt((double)x * x + (double)z * z);
            shakes += x * last[0] + z * last[1] < -900;
            last[0] = x, last[1] = z;
            if (now.far < worst) worst = now.far;
        }
        hits += touched > 0;
        if (touched < 20 || WalkLocked() != who || WalkMotion() >> 8 != 6) continue;
        runs++;
        int from[2] = {AT(0)[0], AT(0)[2]};
        for (int step = 0; step < 16; step++) Circle(who, Point(side + 4, 128));
        int x = AT(0)[0] - from[0], z = AT(0)[2] - from[1], left = sqrt((double)x * x + (double)z * z);
        slow += left < 300 && !(HumanGroup[0][2] & PUSHED) && Away(who) > 1100;
        back += left;
    }
    WalkStick(0, 0);
    printf("duel: locked %d times, %d touch a wall\n", locks, hits);
    printf("duel: %d walls, %d lose the enemy, %d in a step, %d shakes in %d steps, nearest %d, %d leave slowly\n", runs, lost, along / (steps + 1), shakes, steps, worst, slow);
    CHECK(runs > 10 && lost == 0 && shakes <= steps / 50 && slow <= runs / 10);
}

/* DamageControl() asks which one has hit */
extern void *Me_MOTION_C;
static int thrown_at;
int __real_GetItemType(int id);
int __wrap_GetItemType(int id) { thrown_at |= Me_MOTION_C == HumanGroup[0]; return __real_GetItemType(id); }

/* The screen of the VMU, as somebody would see it: what is under the feet is never closed, all of it is known in a while, looking changes
 * nothing of the game, and the mark points to where the player looks */
static void Radars(int show) {
    extern short FieldAttrib;
    extern long AreaMapLastY;
    extern void *FieldArea, *FieldIndex;
    unsigned char lcd[WALK_LCD_BYTES + 1] = {[WALK_LCD_BYTES] = 0xA5}, again[WALK_LCD_BYTES];
    int lit = 0;
    Restart();
    Steps(5, 0);
    void *area = FieldArea, *index = FieldIndex;
    long last = AreaMapLastY;
    short attribute = FieldAttrib;
    for (int i = 0; i < 80; i++) WalkRadar(i % 5 ? 0 : lcd);
    CHECK(area == FieldArea && index == FieldIndex && last == AreaMapLastY && attribute == FieldAttrib && lcd[WALK_LCD_BYTES] == 0xA5);
    GameClock = 0;
    WalkRadar(lcd), WalkRadar(again);
    CHECK(memcmp(lcd, again, sizeof(again)) == 0);
    for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 48; x++) {
            int on = lcd[y * 6 + x / 8] >> (7 - x % 8) & 1;
            lit += on;
            if (show) putchar(on ? '#' : '.');
        }
        if (show) putchar('\n');
    }
    printf("radar: stage %d, %d points\n", StageID, lit);
    CHECK(lit > 20 && lit < 1000);
    int seen[8] = {0};
    for (int way = 0; way < 8; way++) {
        ANGLE(0) = way * 512;
        WalkRadar(lcd);
        for (int y = 0; y < 3; y++) seen[way] = seen[way] << 3 | (lcd[(15 + y) * 6 + 2] & 1) << 2 | lcd[(15 + y) * 6 + 3] >> 6;
        for (int other = 0; other < way; other++) CHECK(seen[way] != seen[other]);
    }
    GameClock = 25; /* it blinks */
    WalkRadar(lcd);
    CHECK((lcd[16 * 6 + 3] & 0x80) == 0);
}

/* Locked, the player parries only with the stick back, as in the PS1: not standing, nor ahead, nor to a side, though the pose is that of the guard */
static void Guards(int i) {
    for (int tank = 0; tank < 2; tank++) { /* the stick goes around it with either control */
        WalkTank = tank;
        CHECK(Ready(i, 2000));
        double around = 0;
        for (int step = 0; step < 12; step++) around += Circle(i, Point(2, 128)).around;
        CHECK(around > 400);
    }
    WalkTank = 0;
    int parried[2] = {0}, hurt[2] = {0}, thrown[2] = {0};
    for (int n = 1; n < Humans; n++) for (int way = 0; way < 4; way++) { /* at rest, ahead, to the right and back */
        int hold = way == 3;
        Restart();
        if (LIFE(n) < 0 || (HumanGroup[n][0] & 0xF0) >= 0x90 || !LockOn(n, 1500)) continue; /* nor the dogs, whose bites are not parried */
        for (int step = 0, last = 0; step < 300 && WalkLocked() == n && Away(n) < 3000; step++) {
            int life = LIFE(0);
            thrown_at = 0;
            if (hold && step % 40 == 0) Meet(n, ANGLE(n), 1200); /* it would go too far away */
            Steps(1, way ? Point((way - 1) * 2, way == 3 ? 45 : 90) : WalkStick(0, 0));
            *(thrown_at ? &thrown[hold] : &hurt[hold]) += LIFE(0) < life; /* what is thrown is not parried */
            parried[hold] += WalkMotion() == 0x500 && last != 0x500;
            last = WalkMotion();
        }
    }
    WalkStick(0, 0);
    printf("guard: parries %d and is hurt %d times, and %d by what is thrown; not stepping back, %d, %d and %d\n", parried[1], hurt[1], thrown[1],
           parried[0], hurt[0], thrown[0]);
    CHECK(parried[0] == 0 && parried[1] > 2 && hurt[0] > 10 && hurt[1] < hurt[0] / 3);
}

/* The dashes to the sides take both characters as far */
static void Sideways(int i) {
    for (int side = 2; side <= 6; side += 4) {
        int far = 0;
        for (int who = i; who < Humans && !far; who++) {
            Restart();
            if (LIFE(who) < 0 || (HumanGroup[who][0] & 0xF0) == 0x90 || !Ready(who, 3000)) continue;
            int from[2] = {AT(0)[0], AT(0)[2]}, good = 1, dashed = 0;
            for (int step = 0; step < 40 && !(dashed && !IsDash(WalkMotion())); step++) {
                Circle(who, step < 3 ? Point(side, 128) | WALK_LOCK | (step > 0) * CROSS : 0);
                dashed |= IsDash(WalkMotion()), good &= Clear(who);
            }
            double x = AT(0)[0] - from[0], z = AT(0)[2] - from[1];
            if (good) far = sqrt(x * x + z * z);
        }
        printf("duel: a dash to side %d goes %d far\n", side, far);
        CHECK(abs(far - (side == 2 ? 1466 : 1655)) < 45); /* the same numbers for both characters */
    }
}

/* How fast it goes with somebody locked, a quarter faster than the 100, 82 and 76 that it was, and slower than the 152 of running free */
static void Pace(int i) {
    static const struct { int side, least, most; } sides[] = {{0, 117, 129}, {2, 93, 109}, {4, 89, 100}, {6, 93, 109}};
    for (WalkTank = 0; WalkTank < 2; WalkTank++) for (int n = 0; n < 4; n++) {
        double speed = 0;
        int clear = 0;
        for (int who = 1; who < Humans && !clear; who++) { /* the first one with room for it */
            Restart();
            if (LIFE(who) < 0 || (HumanGroup[who][0] & 0xF0) == 0x90 || !Ready(who, n == 2 ? 1500 : 3300)) continue;
            speed = 0, clear = 1;
            for (int step = 0; step < 15; step++) { /* and then it is already before that one */
                Around now = Circle(who, Point(sides[n].side, 128));
                if (step >= 6) speed += sqrt(now.nearer * now.nearer + now.around * now.around) / 9;
                clear &= Clear(who);
            }
        }
        printf("pace: side %d%s: %d\n", sides[n].side, WalkTank ? ", tank" : "", (int)speed);
        CHECK(clear);
        CHECK(speed > sides[n].least && speed < sides[n].most);
    }
    WalkTank = 0;
    Restart();
}

/* Where the pieces of the player are, from its feet: as in MadDraw() */
static double turned[15][3][3], place[15][3];
static void Pose(void) {
    unsigned hidden;
    const WalkModel *model = WalkCharacter(0, &hidden);
    for (int i = 0; i < 15; i++) {
        const short *at = WalkMatrix(i), *all = WalkMatrix(-1);
        const int *to = (const int *)(at + 10);
        int above = model->parent[i];
        for (int r = 0; r < 3; r++) {
            place[i][r] = above < 0 ? 0 : place[above][r];
            for (int k = 0; k < 3; k++) {
                double turn = above < 0 ? all[r * 3 + k] / 4096.0 : turned[above][r][k];
                if (k == 0) turned[i][r][0] = turned[i][r][1] = turned[i][r][2] = 0;
                place[i][r] += turn * to[k];
                for (int c = 0; c < 3; c++) turned[i][r][c] += turn * at[k * 3 + c] / 4096;
            }
        }
    }
}

/* After Pose(): how much higher than the head the point of the sword is */
static double SwordUp(void) {
    int piece;
    const void *matrix;
    const WalkModel *weapon = WalkWeapon(0, &piece, &matrix);
    const char *file = weapon->model;
    const int *object = (const int *)(file + 8 + *(const int *)(file + 20) + 12), *to = (const int *)((const short *)matrix + 10);
    const short *vertex = (const short *)((const char *)object + object[0]), *m = matrix;
    double farthest = 0, up = 0;
    CHECK(piece == 13);
    for (int n = 0; n < object[1]; n++, vertex += 4) {
        double y = place[13][1], far = 0;
        for (int r = 0; r < 3; r++) {
            double at = to[r] + (m[r * 3] * vertex[0] + m[r * 3 + 1] * vertex[1] + m[r * 3 + 2] * vertex[2]) / 4096.0;
            y += turned[13][1][r] * at, far += at * at;
        }
        if (far > farthest) farthest = far, up = place[2][1] - y;
    }
    return up;
}

/* A twice, with the stick ahead or not: higher and farther with the second one, that is one for each time in the air */
static void TwoJumps(void) {
    int high[3] = {0}, far[3] = {0}, twice[3] = {0};
    double spun = 0;
    for (int n = 0; n < 3; n++) { /* one; another; and with the stick to the other side */
        Restart();
        Steps(40, 0);
        const int *at = WalkPosition();
        int from[2] = {at[0], at[2]};
        Steps(6, WalkStick(0, -128));
        Steps(1, WalkStick(0, -128) | CROSS);
        for (int step = 0; step < 70; step++) {
            int press = n && step > 8 && step < 40 && step % 4 == 0;
            Steps(1, WalkStick(0, n == 2 && step > 6 ? 128 : -128) | press * CROSS);
            at = WalkPosition();
            if (WalkMotion() == 0x903) {
                static double last;
                Pose();
                double x = place[2][0] - place[0][0], z = place[2][2] - place[0][2], facing = WalkAngle() * TURN;
                double tilt = atan2(-x * sin(facing) - z * cos(facing), place[0][1] - place[2][1]); /* ahead is more */
                if (n == 1 && twice[n]) spun += Folded((tilt - last) / TURN) * TURN;
                last = tilt, twice[n]++;
            }
            if (at[1] < high[n]) high[n] = at[1];
            if (at[1] == 0 && step > 10 && !far[n]) far[n] = sqrt((double)(at[0] - from[0]) * (at[0] - from[0]) + (double)(at[2] - from[1]) * (at[2] - from[1]));
        }
        CHECK(far[n] > 0);
        CHECK((WalkMotion() >> 8) != 9);
    }
    printf("walk: jumps %d high and %d far, twice %d and %d, with the stick back %d and %d\n", -high[0], far[0], -high[1], far[1], -high[2], far[2]);
    CHECK(!twice[0] && !twice[2]);
    printf("walk: the second one turns %d degrees ahead\n", (int)(spun / TURN * 360 / 4096));
    CHECK(high[1] < high[0] - 200 && far[1] > far[0] + 300 && spun > 5.5 && spun < 7);
    WalkStick(0, 0);
    Restart();
}

/* All around with somebody locked: the arms and the torso are those of the guard of the PS1, which is that of stepping back in
 * tank with nobody locked, whichever way the player goes; and the foot on the floor goes along with it, above all backwards */
static void Stances(void) {
    double guard[7][3], far = 0, least[2] = {9, 9};
    int first = 1;
    WalkTank = 1;
    for (; first < Humans; first++) { /* one that lets the player step back, with the sword drawn */
        if (!LockOn(first, 2500) || (HumanGroup[first][0] & 0xF0) == 0x90) continue;
        memcpy(held, AT(first), sizeof(held));
        locking = 0;
        for (int step = 0; step < 60; step++) Circle(first, WalkStick(0, step < 30 ? 0 : 128));
        if (WalkMotion() == 0x602 && WalkLocked() < 0) break;
    }
    CHECK(first < Humans);
    Pose();
    double facing = WalkAngle() * TURN, point = SwordUp();
    for (int i = 1; i < 7; i++) {
        double x = place[i][0] - place[1][0], z = place[i][2] - place[1][2];
        guard[i][0] = x * cos(facing) - z * sin(facing), guard[i][1] = place[i][1] - place[1][1], guard[i][2] = x * sin(facing) + z * cos(facing);
    }
    WalkTank = 0;
    for (int side = 0; side < 16; side++) {
        int clear = 0, motion = 0;
        double went = 0, foot = 0, worst = 0, raised = 0;
        for (int who = 1; who < Humans && !clear; who++) {
            double last[2][3];
            Restart();
            if (LIFE(who) < 0 || (HumanGroup[who][0] & 0xF0) == 0x90 || !Ready(who, side > 4 && side < 12 ? 1500 : 3000)) continue;
            went = foot = worst = raised = 0, clear = 1;
            for (int step = 0; step < 26; step++) { /* before there is a wall */
                double way = (BearingTo(who) + side * 256) * TURN;
                Around now = Circle(who, Point(side / 2.0, 128));
                Pose();
                clear &= Clear(who);
                int low = place[9][1] > place[12][1] ? 0 : 1;
                if (step >= 10) {
                    for (int k = 0; k < 3; k += 2) foot += (place[9 + low * 3][k] - last[low][k]) * (k ? cos(way) : sin(way));
                    went += sqrt(now.nearer * now.nearer + now.around * now.around);
                    facing = WalkAngle() * TURN;
                    raised += SwordUp() / 16;
                    clear &= side <= 4 || side >= 12 || now.nearer * now.nearer + now.around * now.around > 60 * 60; /* nor along one */
                    for (int i = 2; i < 7; i++) {
                        if (i == 4 && !character) continue; /* the arm of the sword, which is raised */
                        double x = place[i][0] - place[1][0], z = place[i][2] - place[1][2], off = 0, at[3];
                        at[0] = x * cos(facing) - z * sin(facing), at[1] = place[i][1] - place[1][1], at[2] = x * sin(facing) + z * cos(facing);
                        for (int k = 0; k < 3; k++) off += (at[k] - guard[i][k]) * (at[k] - guard[i][k]);
                        if (sqrt(off) > worst) worst = sqrt(off);
                    }
                }
                for (int leg = 0; leg < 2; leg++) memcpy(last[leg], place[9 + leg * 3], sizeof(last[leg]));
                motion = WalkMotion();
            }
        }
        int rear = side > 4 && side < 12;
        printf("stance: %d degrees, motion %x: the foot goes along %d%% of the way, the arms are at most %d from those of the guard and the sword %d over the head, not %d\n",
               side * 45 / 2, motion, (int)(100 * foot / went), (int)worst, (int)raised, (int)point);
        CHECK(clear && motion == (rear ? 0x602 : 0x600));
        CHECK(character ? fabs(raised - point) < 100 : raised < -100 && raised > -700); /* Rikimaru has the sword half up; Ayame as she had it */
        if (foot / went < least[rear]) least[rear] = foot / went;
        if (worst > far) far = worst;
    }
    CHECK(far < 130 && least[0] > 0.3 && least[1] > 0.45); /* backwards it was from 0 to 0.3 */
}

/* Crouching it goes more than twice as fast as in the PS1, with either control, and one step of each foot sounds in each turn of the legs */
static void Crouches(void) {
    static const struct { unsigned pad; int motion, speed; } ways[] = {{UP, 0xb01, 38}, {DOWN, 0xb02, 78}, {RIGHT, 0xb03, 58}, {LEFT, 0xb04, 58}};
    for (WalkTank = 0; WalkTank < 2; WalkTank++) for (int n = 0; n < 4; n++) {
        Restart();
        Steps(40, 0);
        Steps(20, CIRCLE);
        Steps(6, CIRCLE | ways[n].pad);
        int far = Steps(5, CIRCLE | ways[n].pad) * 2; /* there is a wall behind */
        printf("walk: crouching %x goes at %d.%d\n", WalkMotion(), far / 10, far % 10);
        CHECK(WalkMotion() == ways[n].motion && abs(far - ways[n].speed * 10) <= 15);
    }
    WalkTank = 0;
}

/* Getting out of the water with each of the others in the way: the player is not pushed back in with all of the body showing */
static void Banks(void) {
    int pushed = 0, outs = 0, tries = 0;
    for (int who = 1; who < Humans; who++) {
        int exits = 0;
        Restart();
        if (LIFE(who) < 0) continue;
        Steps(20, 0);
        AT(0)[0] = 39000, AT(0)[1] = 500, AT(0)[2] = -30000 + who % 4 * 1500;
        memcpy((char *)HumanGroup[0] + 0x48, AT(0), 12);
        ANGLE(0) = 1024;
        for (int step = 0; step < 150 && WalkMotion() != 0x600; step++) {
            unsigned hidden;
            LIFE(0) = 30000, LIFE(who) = 1000;
            if (WalkMotion() == 0x301 && !exits++)
                AT(who)[0] = AT(0)[0] - 250, AT(who)[1] = AT(0)[1], AT(who)[2] = AT(0)[2] + (who & 1 ? 100 : -100);
            Steps(1, UP);
            pushed += WalkMotion() == 0x301 && HumanGroup[0][2] & 0x8000;
            CHECK(WalkCharacter(0, &hidden));
            CHECK(AT(0)[1] < 400 || hidden != 0 || !exits);
        }
        tries++;
        outs += exits && AT(0)[1] < 100;
    }
    printf("walk: gets out of the water %d times of %d, pushed for %d steps\n", outs, tries, pushed);
    CHECK(outs == tries && pushed > 20);
    /* against the rocks at the end of the river there is nowhere to get out to: it swims on, at the same height. And out of the bank, with
     * the stick to a side all the time, it does not go back in */
    for (int n = 0; n < 2; n++) for (int side = 0; side < 8; side++) {
        unsigned hidden;
        int level, up = 0, water = 0, stands = 0;
        WalkStick(0, 0);
        Restart();
        Steps(3, 0);
        AT(0)[0] = n ? 38600 : 44200, AT(0)[1] = 500, AT(0)[2] = n ? -26000 : -28500;
        memcpy((char *)HumanGroup[0] + 0x48, AT(0), 12);
        ANGLE(0) = n ? 1024 : side * 512;
        Steps(3, 0);
        for (int step = 0; step < 120; step++) {
            LIFE(0) = 30000;
            Steps(1, n && step > 12 ? Point(side, 128) : UP);
            CHECK(WalkCharacter(0, &hidden));
            CHECK(WalkMotion() >> 8 != 3 || (WalkWater(&level) && level == AT(0)[1]));
            /* standing up in the water, with nothing hidden, was 50 steps; the game takes one to start getting out */
            stands = AT(0)[1] > 400 && (hidden == 0 || WalkMotion() == 0x301 || AT(0)[1] != 500) ? stands + 1 : 0;
            if (stands > 1) printf("walk: in the river %d, step %d of %d: %x at %d %d %d\n", n, step, side, WalkMotion(), AT(0)[0], AT(0)[1], AT(0)[2]);
            CHECK(stands <= 1);
            if (WalkMotion() == 0x301) up = 1;
            water += up && AT(0)[1] > 400 && WalkMotion() != 0x301;
            if (n && up && WalkMotion() != 0x301) break; /* out, and then the stick can take it back */
        }
        if (n && (!up || water)) printf("walk: with the stick to %d: %d, back in the water %d steps\n", side, up, water);
        CHECK(!n || (up && !water));
    }
    WalkStick(0, 0);
}

/* The stick as the D-pad of the PS1 */
static void Tank(void) {
    WalkTank = 1;
    Restart();
    Steps(40, 0);
    int angle = WalkAngle();
    CHECK(Steps(20, WalkStick(128, 0)) < 100 && abs(Folded(WalkAngle() - angle)) > 300);
    Steps(5, WalkStick(0, 0));
    angle = WalkAngle();
    CHECK(Steps(20, WalkStick(0, 128)) > 200 && WalkMotion() == 0x602 && WalkAngle() == angle); /* steps back */
    Steps(5, WalkStick(0, 0));
    CHECK(Steps(20, WalkStick(0, -128)) > 1000 && WalkMotion() == 0x600);
    WalkStick(0, 0);
    WalkTank = 0;
}

static void Fights(int first) {
    static char done[DUELS];
    int left = DUELS;
    for (int i = 1; i < Humans && left; i++) {
        Restart();
        if (LIFE(i) >= 0 && (HumanGroup[i][0] & 0xF0) != 0x90) left = Duels(i, done);
    }
    for (int n = 0; n < DUELS; n++) if (!done[n]) printf("duel: case %d is never clear\n", n);
    CHECK(left == 0);
    Corners();
    for (int i = first; i < Humans; i++) { /* one with room around */
        Restart();
        int clear = LIFE(i) >= 0 && (HumanGroup[i][0] & 0xF0) != 0x90 && Ready(i, 1500);
        for (int step = 0; step < 150 && clear; step++) Circle(i, Point(2, 128)), clear = Clear(i);
        if (!clear) continue;
        Rounds(i);
        Retreats(i);
        Cancels(i);
        Strikes(i);
        Sideways(1);
        int pivot = 1;
        while ((Restart(), pivot < Humans) && (LIFE(pivot) < 0 || (HumanGroup[pivot][0] & 0xF0) == 0x90 || !Pivots(pivot))) pivot++;
        CHECK(pivot < Humans);
        Chains(i), Pace(i), Stances(), Guards(i);
        return;
    }
    CHECK(!"room");
}

/* L only moves the camera, and smoothly: when it locks, when it lets go, and running past the enemy */
static void Smooth(int i) {
    int fastest[3] = {0}, seen;
    CHECK(LockOn(i, 2500));
    locking = 0;
    Steps(32, 0);
    CHECK(WalkLocked() < 0);
    int x = AT(i)[0], z = AT(i)[2];
    ANGLE(0) = BearingTo(i) + 900;
    Steps(1, LOOK);
    for (int step = 0; step < 40; step++) Do(0), AT(i)[0] = x, AT(i)[2] = z;
    for (int step = 0; step < 135; step++) { /* until it has gone by, and the camera has turned round */
        int part = step < 40 ? 0 : step < 70 ? 1 : 2;
        seen = Seen();
        locking = part == 1 ? 0 : WALK_LOCK;
        Do(part == 2 ? Point(0, 128) : 0);
        AT(i)[0] = x, AT(i)[2] = z;
        if (step == 39) CHECK(WalkLocked() == i && abs(Folded(Seen() - BearingTo(i))) < 60);
        if (step == 40) CHECK(WalkLocked() < 0);
        if (abs(Folded(Seen() - seen)) > fastest[part]) fastest[part] = abs(Folded(Seen() - seen));
    }
    WalkStick(0, 0);
    printf("walk: the camera turns %d of 4096 in a step at most when it locks, %d when it lets go and %d going past the enemy\n", fastest[0], fastest[1], fastest[2]);
    /* 164 from a camera that is still; it was 133 while looking around left it coming back for more than those 40 steps */
    CHECK(fastest[0] < 230 && fastest[1] < 40 && fastest[2] < 200);
}

/* How far from the middle of the screen somebody locked that high is seen, of 120 */
static int Framed(int i, int height) {
    CHECK(LockOn(i, 2500));
    int eye[3], x = AT(i)[0], y = AT(i)[1] + height, z = AT(i)[2];
    const short *view;
    for (int step = 0; step < 25; step++) {
        LIFE(0) = 30000;
        AT(i)[0] = x, AT(i)[1] = y, AT(i)[2] = z;
        Steps(1, 0);
    }
    CHECK(WalkLocked() == i);
    view = WalkCamera(eye);
    double at[3] = {x - eye[0], y - 800 - eye[1], z - eye[2]}, seen[3];
    for (int k = 0; k < 3; k++) seen[k] = (view[k * 3] * at[0] + view[k * 3 + 1] * at[1] + view[k * 3 + 2] * at[2]) / 4096;
    printf("walk: somebody %d higher is seen at %d, %d of the middle\n", -height, (int)(seen[0] * 320 / seen[2]), (int)(seen[1] * 320 / seen[2]));
    return seen[2] > 0 ? abs((int)(seen[1] * 320 / seen[2])) : 1000;
}

/* L with an enemy */
static void Locks(void) {
    int locks = 0, tried = 0, hidden = 0, strafes = 0, centred = 0, first = 0, nearer = 0, farther = 0;
    Restart();
    for (int i = 1; ; i++) {
        WalkStick(0, 0);
        Restart();
        if (i >= Humans) break;
        int page = HumanGroup[i][0] & 0xF0;
        if (LIFE(i) < 0) continue;
        int good = 0, locked = LockOn(i, 2500);
        if (page == 0x90) { CHECK(!locked); continue; }
        tried++;
        if (!locked) { hidden++; continue; }
        locks++;
        if (!first) first = i;
        Steps(1, 0);
        for (int step = 0; step < 60 && WalkLocked() == i && LIFE(0) > 0; step++) {
            LIFE(0) = 30000;
            Steps(1, 0);
            int family = WalkMotion() >> 8, bearing = BearingTo(i);
            if (family == 5 || family == 0) good += abs(Folded(Seen() - bearing)) < 250;
        }
        centred += good;
        int before = strafes;
        for (int step = 0; step < 30 && WalkLocked() == i; step++) {
            LIFE(0) = 30000;
            Steps(1, WalkStick(128, 0) | WALK_LOCK | (step ? CROSS : 0));
            if (IsDash(WalkMotion())) strafes = before + 1;
        }
        printf("walk: locked %d of type %x, centred %d of 60\n", i, HumanGroup[i][0], good);
        for (int y = -128; y <= 128; y += 256) { /* nearer and farther */
            if (!LockOn(i, 2500)) continue;
            int held[2] = {AT(i)[0], AT(i)[2]};
            for (int step = 0; step < 20; step++) Do(0), AT(i)[0] = held[0], AT(i)[2] = held[1]; /* the camera comes */
            int far = Away(i);
            for (int step = 0; step < 15; step++) {
                LIFE(0) = 30000;
                Steps(1, WalkStick(0, y));
            }
            if (y < 0) nearer += Away(i) < far - 300;
            if (y > 0) farther += Away(i) > far + 300;
        }
    }
    WalkStick(0, 0);
    printf("walk: locks %d of %d, %d behind something or with another nearer, %d dashes beside them, %d nearer, %d farther\n",
           locks, tried, hidden, strafes, nearer, farther);
    CHECK(locks > tried / 2 && strafes >= locks - 2 && centred > locks * 30);
    CHECK(nearer > locks / 2 && farther > locks / 2);
    CHECK(Framed(first, 0) < 100 && Framed(first, -1200) < 100 && Framed(first, 1200) < 100);
    Toggle(first);
    Fights(first);
    Smooth(first);
    Walls(); /* and Corners(), with somebody locked */
    for (int i = 1; i < Humans; i++) { /* from behind the player, and dead */
        Restart();
        if (LIFE(i) < 0) continue;
        Meet(i, ANGLE(i) + 2048, 2500);
        GameClock = 29;
        Steps(1, 0);
        ANGLE(0) = ANGLE(i) + 2048;
        Steps(1, WALK_LOCK);
        CHECK(WalkLocked() != i);
        Steps(1, 0);
        if (!LockOn(i, 2500)) continue;
        LIFE(i) = 0;
        Steps(1, 0);
        CHECK(WalkLocked() != i);
        break;
    }
}

/* Whether the map is there: a sprite of 192 x 150, where chart.tpd says */
static int Chart(void) {
    int count;
    const WalkPacket *packet = WalkPackets(&count);
    for (; count--; packet++)
        if (packet->length == 9 && (packet->words[8] & 255) - (packet->words[2] & 255) == 192 && (packet->words[2] >> 8 & 255) == 106 &&
            packet->words[2] >> 16 == (361 << 6 | 704 >> 4) && (packet->words[4] >> 16 & 0x1F) == (16 | 704 >> 6)) return 1;
    return 0;
}
static void Map(void) {
    Restart();
    Steps(40, 0);
    CHECK(!Chart());
    int item = ItemCursor;
    for (int step = 0; step < 40; step++) {
        Steps(1, SELECT);
        CHECK(Chart());
    }
    CHECK(Steps(20, SELECT | UP) > 500 && Chart()); /* the game goes on */
    Steps(1, 0);
    CHECK(!Chart() && ItemCursor == item);
    MotionFile good = chart;
    for (int n = 0; n < 2000; n++) {
        MotionFile bad = Copy(good);
        bad.size = n & 1 ? bad.size : rand() % 80;
        MotionFile cut = Copy(bad);
        free(bad.data);
        if (n & 1) ((u_char *)cut.data)[rand() % 40] = rand();
        DrawChart(&cut); /* it only must not read outside of it */
        free(cut.data);
    }
    CHECK(DrawChart(&good) == 0);
}

/* Each door opens when the player touches it, and is closed again after a restart */
static void Doors(void) {
    extern int misc[200][9];
    int doors = 0;
    Restart();
    for (int i = 0; i < 200; i++) {
        if (misc[i][0] == 0) continue;
        const short *angle = (short *)&misc[i][7];
        doors++;
        Restart();
        CHECK(*angle == 0);
        int *at = (int *)WalkPosition();
        at[0] = misc[i][1] + 300, at[1] = 0, at[2] = misc[i][3] + 300;
        memcpy((char *)HumanGroup[0] + 0x48, at, 12);
        const void *matrix;
        int shown = 0;
        for (int step = 0; step < 60; step++) {
            Steps(1, step > 15 ? UP : 0);
            unsigned hidden;
            for (int n = 0; WalkObject(n, &matrix, &hidden); n++) shown = n + 1;
        }
        CHECK(shown > 0 && abs(*angle) > 900);
    }
    Restart();
    moves = 0;
    Steps(10, 0);
    printf("walk: %d doors open\n", doors);
    CHECK(doors == 5 && moves == 20);
}

/* Goes to each enemy and hits it. Returns how many die */
static int Fight(void) {
    int killed = 0, hurt = 0, spared = 0;
    Restart();
    Steps(2, 0);
    for (int i = 1; i < Humans; i++) {
        int life = LIFE(i);
        void *who = HumanGroup[i];
        if (life < 0) { spared++; continue; } /* the cat: nothing hurts it */
        for (int hit = 0; hit < 60 && LIFE(i) > 0; hit++) {
            LIFE(0) = 100; /* it hits back */
            Meet(i, WalkAngle() + 2048, 900);
            Steps(hit ? 2 : 40, 0);
            Steps(1, SQUARE);
            Steps(30, 0);
        }
        hurt += LIFE(i) < life;
        if (LIFE(i) <= 0) {
            Steps(200, 0);
            CHECK(HumanGroup[i] != who || HumanGroup[i][1] == 17 || (HumanGroup[i][1] == 8 && AT(i)[1] > 20000) ||
                  ((HumanGroup[i][2] & 0x80) && AT(i)[1] - AT(0)[1] > 10000)); /* STAT_DEAD, and stays so, or fell where there is no floor, or so far that the game stops it (ATTR_SUSPEND); or another one has come instead of who ran away for help */
            killed++;
        }
    }
    printf("walk: %d enemies, %d hurt, %d killed\n", Humans - 1, hurt, killed);
    return killed + spared;
}

/* The subtitles of the movie of the training, in this language and with each of the voices, and with anything in them */
static void Captions(void) {
    static const char *const voices[] = {"en", "ja", "fr", "it"};
    int count, changes;
    for (int voice = 0; voice < 4; voice++) {
        char path[32];
        sprintf(path, "training/%s.txt", voices[voice]);
        MotionFile lines = Read(path);
        MenuCaption(&lines, 0);
        WalkPackets(&count);
        CHECK(count == 0); /* before the first one */
        changes = glyphs = 0;
        for (int frame = 1; frame < 250; frame++) {
            int before = glyphs;
            MenuCaption(&lines, frame);
            const WalkPacket *packet = WalkPackets(&count);
            CHECK(count > 0);
            changes += glyphs != before;
            for (int i = 0; i < count; i++) CHECK(packet[i].length == 9);
        }
        CHECK(changes == (WalkLanguage == WALK_ITALIAN ? 5 : 7));
        corrupting = 1;
        for (int n = 0; n < 500; n++) {
            MotionFile bad = lines;
            bad.size = rand() % (lines.size + 1);
            bad = Copy(bad);
            for (int i = 0; i < 4 && bad.size; i++) ((u_char *)bad.data)[rand() % bad.size] = i & 1 ? rand() : '\n';
            for (int frame = 0; frame < 250; frame += 7) MenuCaption(&bad, frame);
            free(bad.data);
        }
        corrupting = 0;
        free(lines.data);
    }
    printf("walk: the subtitles of the training\n");
}

/* What the VMU has is how it starts; and when there is none, or something else in it, it starts as always */
static void Cards(int language, int voices) {
    const u_char *state = (const u_char *)tenchu_state;
    int music = state[0x5a], other = WalkLanguage, spoken = WalkVoices, size = stored_size, taken = 0;
    u_char whole[sizeof(stored)];
    for (int way = 0; way < 2000; way++) {
        WalkTank = WalkCameraMode = WalkInvertCamera = 0, WalkLanguage = language, WalkVoices = voices;
        *(int *)tenchu_state = 0;
        MenuState();
        CHECK(state[0x5a] != music);
        inserted = way != 1;
        stored_size = way == 2 ? 0 : size;
        if (way == 3) memcpy(whole, stored, sizeof(stored));
        if (way > 3) {
            memcpy(stored, whole, sizeof(stored));
            for (int i = 0; i <= way % 4; i++) stored[way % 3 ? rand() % size : size - 1 - rand() % 8] = rand();
        }
        MenuRecover();
        int same = state[0x5a] == music && WalkTank == 1 && WalkInvertCamera == 1 && WalkCameraMode == WALK_CAMERA_FOLLOW && WalkLanguage == other && WalkVoices == spoken;
        if (way == 0 || way == 3) CHECK(same && state[0x58] == 2);
        if (way == 1 || way == 2) CHECK(!same && WalkLanguage == language);
        CHECK(WalkLanguage >= 0 && WalkLanguage < WALK_LANGUAGES && WalkVoices >= 0 && WalkVoices < WALK_VOICES && WalkCameraMode >= 0 && WalkCameraMode < WALK_CAMERAS);
        CHECK(WalkTank >= 0 && WalkTank < 2 && WalkInvertCamera >= 0 && WalkInvertCamera < 2 && state[0x58] < 3 && (state[6] < 4 || state[6] == 0xFF));
        taken += same;
    }
    WalkTank = WalkCameraMode = WalkInvertCamera = 0, WalkLanguage = language, WalkVoices = voices;
    inserted = 1;
    stored_size = 0;
    printf("walk: the VMU, and %d times with something wrong that does not matter\n", taken);
}

/* The editor has its own test, test_trial.c: here, only that the title goes to it and goes on */
void __wrap_RunTrial(void) {}

/* The title, the choice of character and of items, the pause and giving up, pressing anything */
static void Screens(void) {
    int chosen[2] = {0};
    int trained = 0; /* before the training there are no items to choose, so it does not end with it */
    for (int n = 0; n < 12 || !chosen[0] || !chosen[1] || trained; n++) {
        CHECK(n < 60);
        answer = 0;
        if (__builtin_setjmp(out)) CHECK(0);
        int before = movies[WALK_TRAINING];
        tenchu_state[0x60] = tenchu_state[0x61] = n % 3; /* StageNoMAX */
        int who = MenuTitle();
        trained = movies[WALK_TRAINING] > before;
        CHECK(who == 0 || who == 1);
        int order = 0; /* only the mission after the last one that was finished is open */
        while (!trained && StageID != ((const int[]){0, 1, 2, 9, 10, 3, 4, 5, 6, 7})[order]) CHECK(++order < 10);
        CHECK(trained ? StageID == 8 : order <= n % 3);
        chosen[who]++;
    }
    CHECK(movies[WALK_OPENING] + movies[WALK_TRAINING] > 0);
    Captions();
    MenuLoading();
    CHECK(Init(Copy(area)) == 0);
    for (int n = 0; n < 20; n++) {
        static int start;
        answer = 0;
        start = frames;
        limit = frames + 300; /* and then start */
        MenuItems(n % 3);
        CHECK(frames > start + 290 && WalkMenu && tenchu_state[6] == n % 3);
        limit = 0;
        const u_char *taken = (u_char *)tenchu_state + 7;
        int kinds = 0, all = 0;
        for (int i = 1; i < 20; i++) kinds += taken[i] != 0, all += taken[i];
        CHECK(taken[0] == 255 && kinds < 8 && all <= 20);
        Restart();
        CHECK(!WalkMenu);
        unsigned hidden;
        Step(0);
        CHECK(WalkCharacter(0, &hidden));
    }
    answer = START;
    Steps(20, 0);
    int clock = GameClock, before = frames;
    went = 0;
    Steps(1, START); /* and goes on by itself */
    CHECK(frames > before && !went && GameClock == clock + 1);
    static const unsigned health[] = {4, 8, RIGHT, DOWN, LEFT, UP, 0};
    LIFE(0) = 5;
    Steps(1, 0);
    script = health;
    Steps(1, START);
    printf("walk: the life with the code of the pause, %d\n", LIFE(0));
    CHECK(LIFE(0) > 50);
    script = 0;
    Steps(20, 0);
    answer = START | SELECT;
    Steps(1, 0);
    Steps(1, START);
    CHECK(went == MENU && MenuNext(went) == MENU_TO_TITLE);
    printf("walk: the screens, %d times Rikimaru and %d Ayame\n", chosen[0], chosen[1]);
}

/* In and out of the stage, as main.c does: what is over the picture is still there, and nothing is left behind */
static void Again(void) {
    extern unsigned __sanitizer_get_current_allocated_bytes(void);
    unsigned used = 0;
    for (int entry = 1; entry <= 6; entry++) {
        int signs = 0, bars = 0, count;
        if (__builtin_setjmp(out)) CHECK(0);
        answer = CIRCLE;
        MenuTitle();
        MenuLoading();
        MotionFile map = Copy(area);
        static MotionFile last;
        CHECK(Init(map) == 0);
        free(last.data);
        last = map;
        MotionFile sounds = Own("sounds.vab"), exact = Copy(sounds);
        free(sounds.data);
        CHECK(WalkSound(&exact) == 0);
        answer = START;
        MenuItems(0);
        srand(1);
        Restart();
        Steps(40, 0);
        for (int step = 0; step < 120; step++) {
            if (step % 60 == 0) Meet(2 + step / 60, ANGLE(2 + step / 60) + 2048, 2000);
            LIFE(0) = 30000;
            Steps(1, 0);
            const WalkPacket *packet = WalkPackets(&count);
            for (; count--; packet++) {
                int clut = packet->words[2] >> 16, x = (clut & 63) * 16, y = clut >> 6;
                if (packet->length != 9 || x != 352) continue;
                bars += y == 480 || y == 481, signs += y >= 483 && y <= 486;
            }
        }
        unsigned now = __sanitizer_get_current_allocated_bytes();
        printf("walk: entry %d: the bar %d times and the sign %d, %d bytes more\n", entry, bars, signs, entry > 1 ? (int)(now - used) : 0);
        CHECK(bars == 2 * 120 && signs > 0 && (entry < 4 || (int)(now - used) < 100));
        used = now;
        went = 0;
        answer = START | SELECT; /* gives up */
        if (!__builtin_setjmp(out)) for (int i = 0; i < 4; i++) WalkStep(i & 1 ? START : 0);
        CHECK(went == MENU && MenuNext(went) == MENU_TO_TITLE);
    }
}

/* The files of the stage that is in StageID, as LoadStage() of main.c */
static void Enter(int number) {
    char name[] = "layout1";
    tenchu_state[5] = StageID; /* CHOSEN_STAGE, as ChooseChapter() */
    name[6] = '0' + number;
    motion[0] = Load("common.amd"), motion[1] = Own("model.amd"), motion[2] = Load("stage.amd");
    area = Load("stage.acm"), tables = Load("main.dat"), layout = Load(name), images = Load("images.tpd");
    events = Load("stage.esd"), scenes = Own((const char *[]){"en.cad", "ja.cad", "fr.cad", "it.cad"}[WalkVoices]);
    construction = Load("stage.con"), scrolls = Load("scroll.tpd"), chart = Load("chart.tpd");
    if (StageID == WALK_SHIP) boss = Load("boss.acm");
}

/* Wins, and chooses to go on. Returns where to */
static int Next(void) {
    int from = StageID, to;
    went = 0;
    answer = CIRCLE;
    for (int i = 0; i < 3000 && !went; i++) LIFE(0) = 1000, Steps(1, 0);
    answer = START;
    CHECK(went == MAIN);
    to = MenuNext(went);
    printf("stages: from %d to %d, %d\n", from, StageID, to);
    return to;
}

/* The second stage, that comes after the first one or is chosen: its enemies, its scenes and its end; and back to the first one, with
 * its doors. It is walked from its start with the three layouts */
static void Second(void) {
    int killed = 0, there = 0;
    CHECK(StageID == 1);
    for (int number = 1; number <= 3; number++) {
        Enter(number);
        CHECK(Init(Copy(area)) == 0);
        CheckSounds();
        play_count = 0;
        Restart();
        CHECK(WalkPosition()[0] == -92745 && WalkPosition()[2] == 59694);
        Steps(30, 0);
        printf("stage 2, layout %d: %d people, plays", number, Humans);
        for (int i = 0; i < play_count; i++) printf(" %d", plays[i]);
        printf("\n");
        CHECK(play_count > 0 && Steps(60, UP) > 1000);
        for (int i = 1; i < Humans; i++) there++;
        void *story = StageEvent;
        StageEvent = Event[0] = Event[1] = 0;
        killed += Fight();
        StageEvent = story;
        Restart();
        Steps(20, 0);
        play_count = 0;
        AT(0)[0] = 60000, AT(0)[1] = -6000, AT(0)[2] = 40000; /* to whom the message is for */
        memcpy((char *)HumanGroup[0] + 0x48, AT(0), 12);
        CHECK(Next() == MENU_TO_STAGE && StageID == 2);
        StageID = 1;
        PLAYED(character ? 20 : 19, 110);
    }
    printf("stage 2: %d of %d can be killed\n", killed, there);
    CHECK(killed > there * 3 / 4); /* the test does not get to fight those on the narrowest roofs */
    StageID = 0; /* and the first one, after it */
    Enter(1);
    CHECK(Init(Copy(area)) == 0);
    Steps(60, 0);
    Put(2000, 8000), Steps(1, 0);
    for (int i = 1; i < Humans; i++) if (HumanGroup[i][0] == 0x81) LIFE(i) = 0;
    Steps(60, 0);
    Put(-34000, 5000), Steps(1, 0);
    for (int i = 1; i < Humans; i++) if (HumanGroup[i][0] == 0x80) LIFE(i) = 0;
    CHECK(Next() == MENU_TO_STAGE && StageID == 1);
    StageID = 0;
    StageEvent = Event[0] = Event[1] = 0;
    Doors();
}

/* The third stage, that comes after the second one: with the three layouts, who is there moves with the motions of STAGE3.AMD; the
 * scenes with Goo and with Onikage are played, and after it comes the fourth one */
static void Third(void) {
    enum { GOO = 0x83 };
    int killed = 0, there = 0;
    StageID = 2;
    for (int number = 1; number <= 3; number++) {
        Enter(number);
        CHECK(Init(Copy(area)) == 0);
        CheckSounds();
        play_count = 0;
        Restart();
        CHECK(WalkPosition()[0] == 3804 && WalkPosition()[2] == 9390);
        Steps(30, 0);
        printf("stage 3, layout %d: %d people, plays", number, Humans);
        for (int i = 0; i < play_count; i++) printf(" %d", plays[i]);
        printf("\n");
        CHECK(play_count > 0 && Steps(60, UP) > 1000);
        CHECK(Find(GOO));
        for (int i = 1; i < Humans; i++) there++;
        void *story = StageEvent;
        StageEvent = Event[0] = Event[1] = 0;
        killed += Fight();
        StageEvent = story;
        for (int skip = 0; skip < 2; skip++) {
            skipping = skip;
            tenchu_state[6] = number - 1; /* as MenuItems(), before each time */
            Restart();
            Steps(20, 0);
            play_count = 0;
            AT(0)[0] = -51500, AT(0)[1] = -21000, AT(0)[2] = 126500; /* to where the captive is */
            memcpy((char *)HumanGroup[0] + 0x48, AT(0), 12);
            Steps(2, 0);
            CHECK(play_count >= 2 && plays[play_count - 1] == 111 && plays[play_count - 2] == 21);
            Withstand(GOO);
            LIFE(Find(GOO)) = 1;
            play_count = went = 0;
            answer = CIRCLE; /* goes on, on the screens after it */
            for (int i = 0; i < 100 && !went; i++) {
                LIFE(0) = 1000;
                if (LIFE(Find(GOO)) > 0) Meet(Find(GOO), WalkAngle() + 2048, 900);
                Steps(1, SQUARE);
                for (int step = 0; step < 30 && !went; step++) Steps(1, 0);
            }
            answer = START;
            CHECK(went == MAIN && MenuNext(went) == MENU_TO_STAGE && StageID == 9);
            StageID = tenchu_state[5] = 2;
            CHECK(plays[0] == (character ? 24 : 23) && plays[1] == 110);
        }
        skipping = 0;
    }
    printf("stage 3: %d of %d can be killed\n", killed, there);
    CHECK(killed > there / 2);
}

/* The fourth mission, which is the stage 9 */
static void Fourth(void) {
    int killed = 0, there = 0;
    StageID = 9;
    for (int number = 1; number <= 3; number++) {
        Enter(number);
        CHECK(Init(Copy(area)) == 0);
        CheckSounds();
        play_count = 0;
        Restart();
        CHECK(WalkPosition()[0] == -50000 && WalkPosition()[2] == -22500);
        Steps(30, 0);
        printf("stage 4, layout %d: %d people, plays", number, Humans);
        for (int i = 0; i < play_count; i++) printf(" %d", plays[i]);
        printf("\n");
        CHECK(play_count > 0 && Steps(60, UP) > 1000);
        for (int i = 1; i < Humans; i++) there++;
        void *story = StageEvent;
        StageEvent = Event[0] = Event[1] = 0;
        killed += Fight();
        StageEvent = story;
        for (int skip = 0; skip < 2; skip++) { /* she waits at the start, and her brother at the end */
            enum { SENJURO = 0x8b, TAZU = 0x8c };
            skipping = skip;
            tenchu_state[6] = number - 1;
            play_count = 0;
            Restart();
            Steps(20, 0);
            CHECK(plays[0] == 58 + character);
            for (int boss = TAZU; boss >= SENJURO; boss--) {
                play_count = went = 0;
                if (boss == SENJURO) {
                    int *at = AT(0), *to = AT(Find(boss));
                    at[0] = to[0] + 500, at[1] = to[1], at[2] = to[2] - 3000;
                    memcpy((char *)HumanGroup[0] + 0x48, at, 12);
                    Steps(4, 0);
                    CHECK(plays[0] == 63 + character);
                }
                LIFE(Find(boss)) = 1;
                answer = CIRCLE;
                for (int i = 0; i < 100 && !went && LIFE(Find(boss)) > 0; i++) {
                    LIFE(0) = 1000;
                    Meet(Find(boss), WalkAngle() + 2048, 900);
                    Steps(1, SQUARE);
                    for (int step = 0; step < 30 && !went; step++) Steps(1, 0);
                }
                for (int i = 0; i < 200 && !went; i++) LIFE(0) = 1000, Steps(1, 0);
                answer = START;
                printf("stage 4: against %x, it plays", boss);
                for (int i = 0; i < play_count; i++) printf(" %d", plays[i]);
                printf("\n");
            }
            CHECK(went == MAIN && MenuNext(went) == MENU_TO_STAGE && StageID == 10);
            StageID = tenchu_state[5] = 9;
        }
        skipping = 0;
    }
    printf("stage 4: %d of %d can be killed\n", killed, there);
    CHECK(killed > there * 3 / 4);
}

/* The fifth mission, which is the stage 10, after which comes the 3. Its guard, Hikone, tells where the minister is; to Rikimaru he
 * surrenders, and Ayame has to kill him */
static void Fifth(void) {
    enum { HIKONE = 0x8d, KATAOKA = 0x8e };
    int killed = 0, there = 0;
    StageID = 10;
    for (int number = 1; number <= 3; number++) {
        Enter(number);
        CHECK(Init(Copy(area)) == 0);
        CheckSounds();
        play_count = 0;
        Restart();
        CHECK(WalkPosition()[0] == -48000 && WalkPosition()[2] == -62000);
        Steps(30, 0);
        printf("stage 5, layout %d: %d people, plays", number, Humans);
        for (int i = 0; i < play_count; i++) printf(" %d", plays[i]);
        printf("\n");
        CHECK(plays[0] == 69 && plays[1] == 70 && Steps(60, UP) > 1000);
        for (int i = 1; i < Humans; i++) there++;
        void *story = StageEvent;
        StageEvent = Event[0] = Event[1] = 0;
        killed += Fight();
        StageEvent = story;
        for (int skip = 0; skip < 2; skip++) {
            skipping = skip;
            tenchu_state[6] = number - 1;
            Restart();
            Steps(20, 0);
            play_count = went = verses = 0;
            answer = CIRCLE;
            AT(0)[0] = 25500, AT(0)[1] = -1000, AT(0)[2] = 1500; /* the room of the guard */
            memcpy((char *)HumanGroup[0] + 0x48, AT(0), 12);
            Steps(4, 0);
            CHECK(plays[0] == 71 + character && plays[1] == 111);
            CHECK(Find(HIKONE) && LIFE(Find(HIKONE)) > 50);
            play_count = 0;
            LIFE(Find(HIKONE)) = 50;
            for (int i = 0; i < 400 && play_count < 2; i++) LIFE(0) = 1000, Steps(1, 0);
            CHECK(plays[0] == 73 + character);
            for (int i = 0; i < 400; i++) LIFE(0) = 1000, Steps(1, 0);
            play_count = 0;
            AT(0)[0] = -20500, AT(0)[1] = -1000, AT(0)[2] = -3000; /* that of the minister */
            memcpy((char *)HumanGroup[0] + 0x48, AT(0), 12);
            Steps(4, 0);
            CHECK(plays[0] == 76 + character);
            for (int i = 0; character && i < 100 && !went && LIFE(Find(KATAOKA)) > 0; i++) {
                LIFE(0) = 1000, LIFE(Find(KATAOKA)) = 1;
                Meet(Find(KATAOKA), WalkAngle() + 2048, 900);
                Steps(1, SQUARE);
                for (int step = 0; step < 30 && !went; step++) Steps(1, 0);
            }
            for (int i = 0; i < 400 && !went; i++) LIFE(0) = 1000, Steps(1, 0);
            answer = START;
            printf("stage 5: at the end, it plays");
            for (int i = 0; i < play_count; i++) printf(" %d", plays[i]);
            printf("\n");
            CHECK(went == MAIN && MenuNext(went) == MENU_TO_STAGE && StageID == 3);
            StageID = 10;
            CHECK(verses == (!character && WalkVoices == WALK_VOICES_JAPANESE ? 6 : 0)); /* the poem of Kataoka */
            tenchu_state[5] = StageID;
        }
        skipping = 0;
    }
    printf("stage 5: %d of %d can be killed\n", killed, there);
    CHECK(killed > there / 2);
}

/* The sixth mission, which is the stage 3, after which comes the 4. At the top of the statue is the monk who has swallowed the stone,
 * and after him Onikage, who goes away when he has had enough */
static void Sixth(void) {
    enum { MONK = 0x84, ONIKAGE = 0x8a };
    int killed = 0, there = 0;
    StageID = 3;
    for (int number = 1; number <= 3; number++) {
        Enter(number);
        CHECK(Init(Copy(area)) == 0);
        CheckSounds();
        play_count = 0;
        Restart();
        CHECK(WalkPosition()[0] == -119 && WalkPosition()[1] == 12000);
        Steps(30, 0);
        printf("stage 6, layout %d: %d people, plays", number, Humans);
        for (int i = 0; i < play_count; i++) printf(" %d", plays[i]);
        printf("\n");
        CHECK(plays[0] == 103 && Steps(60, UP) > 1000);
        for (int i = 1; i < Humans; i++) there++;
        void *story = StageEvent;
        StageEvent = Event[0] = Event[1] = 0;
        killed += Fight();
        StageEvent = story;
        for (int skip = 0; skip < 4; skip++) { /* the last two times each of them wins, and has something to say */
            skipping = skip == 1;
            tenchu_state[6] = number - 1;
            Restart();
            Steps(20, 0);
            play_count = went = 0;
            answer = CIRCLE;
            AT(0)[0] = 25000, AT(0)[1] = -10000, AT(0)[2] = 36000; /* the top of the statue */
            memcpy((char *)HumanGroup[0] + 0x48, AT(0), 12);
            Steps(8, 0);
            printf("stage 6: on the statue, it plays");
            for (int i = 0; i < play_count; i++) printf(" %d", plays[i]);
            printf("\n");
            CHECK(plays[0] == 25 + character && Find(MONK) && LIFE(Find(MONK)) > 0);
            for (int boss = MONK; boss <= ONIKAGE; boss += ONIKAGE - MONK) {
                play_count = 0;
                CHECK(Find(boss) && !went);
                if (skip == (boss == MONK ? 2 : 3)) {
                    Meet(Find(boss), ANGLE(Find(boss)), 1500);
                    for (int i = 0; i < 3000 && LIFE(0) > 0; i++) LIFE(0) = 1, Steps(1, 0); /* until a blow */
                    play_count = 0;
                    for (int i = 0; i < 400 && !play_count; i++) Steps(1, 0);
                    printf("stage 6: %x wins, and it plays %d\n", boss, play_count ? plays[0] : 0);
                    CHECK(play_count && plays[0] == (boss == MONK ? 27 : 31));
                    break;
                }
                for (int i = 0; i < 100 && !went && Find(boss) && LIFE(Find(boss)) > (boss == ONIKAGE ? 100 : 0); i++) {
                    LIFE(0) = 1000, LIFE(Find(boss)) = boss == ONIKAGE ? 101 : 1;
                    Meet(Find(boss), WalkAngle() + 2048, 900);
                    Steps(1, SQUARE);
                    for (int step = 0; step < 30 && !went; step++) Steps(1, 0);
                }
                for (int i = 0; i < 400 && !went && (boss == ONIKAGE || !Find(ONIKAGE)); i++) LIFE(0) = 1000, Steps(1, 0);
                printf("stage 6: against %x, it plays", boss);
                for (int i = 0; i < play_count; i++) printf(" %d", plays[i]);
                printf("\n");
                if (boss == MONK) CHECK(play_count && plays[0] == 28 + character);
            }
            answer = START;
            if (skip >= 2) continue;
            CHECK(went == MAIN && MenuNext(went) == MENU_TO_STAGE && StageID == WALK_SHIP);
            StageID = tenchu_state[5] = 3;
        }
        skipping = 0;
    }
    printf("stage 6: %d of %d can be killed\n", killed, there);
    CHECK(killed > there / 2);
}

/* The seventh mission, which is the stage 4, after which comes the 5. On the ship is its captain, who walks on an area of his own */
static void Seventh(void) {
    enum { BALMER = 0x85 };
    int killed = 0, there = 0;
    StageID = WALK_SHIP;
    for (int number = 1; number <= 3; number++) {
        Enter(number);
        MotionFile whole = boss;
        boss.size = 40; /* cut */
        CHECK(Init(Copy(area)) < 0);
        boss = whole;
        CHECK(Init(Copy(area)) == 0);
        CheckSounds();
        play_count = 0;
        Restart();
        printf("stage 7: from %d %d %d\n", WalkPosition()[0], WalkPosition()[1], WalkPosition()[2]);
        Steps(30, 0);
        printf("stage 7, layout %d: %d people, plays", number, Humans);
        for (int i = 0; i < play_count; i++) printf(" %d", plays[i]);
        printf("\n");
        CHECK(plays[0] == 104 && Steps(60, UP) > 1000);
        for (int i = 1; i < Humans; i++) there++;
        void *story = StageEvent;
        StageEvent = Event[0] = Event[1] = 0;
        killed += Fight();
        StageEvent = story;
        for (int skip = 0; skip < 3; skip++) { /* the last time he wins, and has something to say */
            skipping = skip == 1;
            tenchu_state[6] = number - 1;
            Restart();
            Steps(20, 0);
            play_count = went = 0;
            answer = CIRCLE;
            AT(0)[0] = 0, AT(0)[1] = -4000, AT(0)[2] = -28000; /* the deck */
            memcpy((char *)HumanGroup[0] + 0x48, AT(0), 12);
            Steps(8, 0);
            printf("stage 7: on the ship at %d %d %d, it plays", WalkPosition()[0], WalkPosition()[1], WalkPosition()[2]);
            for (int i = 0; i < play_count; i++) printf(" %d", plays[i]);
            printf("\n");
            CHECK(plays[0] == 32 + character && plays[1] == 114 && Find(BALMER) && LIFE(Find(BALMER)) > 0);
            int walked = 0, low = AT(Find(BALMER))[1], high = low;
            for (int i = 0; i < 300; i++) { /* he walks, and does not leave the deck */
                int x = AT(Find(BALMER))[0], z = AT(Find(BALMER))[2], y;
                LIFE(0) = 1000, Steps(1, 0);
                y = AT(Find(BALMER))[1];
                walked += abs(AT(Find(BALMER))[0] - x) + abs(AT(Find(BALMER))[2] - z);
                if (y < low) low = y;
                if (y > high) high = y;
            }
            printf("stage 7: he walks %d, from %d to %d high, and is at %d %d\n", walked, low, high, AT(Find(BALMER))[0], AT(Find(BALMER))[2]);
            CHECK(walked > 1000 && low > -9000 && high < -2000);
            play_count = 0;
            if (skip == 2) {
                for (int i = 0; i < 3000 && LIFE(0) > 0; i++) { /* until a blow; in the water he would say nothing, so towards the middle of the deck */
                    const int *him = AT(Find(BALMER));
                    double x = -1000 - him[0], z = -28000 - him[2], far = sqrt(x * x + z * z) + 1;
                    if (i % 60 == 0) {
                        AT(0)[0] = him[0] + x / far * 1200, AT(0)[1] = him[1] - 300, AT(0)[2] = him[2] + z / far * 1200;
                        memcpy((char *)HumanGroup[0] + 0x48, AT(0), 12);
                    }
                    LIFE(0) = 1, Steps(1, 0);
                }
                for (int i = 0; i < 400 && !play_count; i++) Steps(1, 0);
                printf("stage 7: he wins at %d %d %d, life %d, and it plays %d\n", WalkPosition()[0], WalkPosition()[1], WalkPosition()[2], LIFE(0), play_count ? plays[0] : 0);
                CHECK(play_count && plays[0] == 36);
                continue;
            }
            for (int i = 0; i < 100 && !went && LIFE(Find(BALMER)) > 0; i++) {
                LIFE(0) = 1000, LIFE(Find(BALMER)) = 1;
                Meet(Find(BALMER), WalkAngle() + 2048, 900);
                Steps(1, SQUARE);
                for (int step = 0; step < 30 && !went; step++) Steps(1, 0);
            }
            for (int i = 0; i < 400 && !went; i++) LIFE(0) = 1000, Steps(1, 0);
            answer = START;
            printf("stage 7: at the end, it plays");
            for (int i = 0; i < play_count; i++) printf(" %d", plays[i]);
            printf("\n");
            CHECK(play_count && plays[0] == 34 + character);
            CHECK(went == MAIN && MenuNext(went) == MENU_TO_STAGE && StageID == 5);
            StageID = tenchu_state[5] = WALK_SHIP;
        }
        skipping = 0;
    }
    printf("stage 7: %d of %d can be killed\n", killed, there);
    CHECK(killed > there / 2);
}

/* The eighth mission, which is the stage 5, after which comes the 6: without a boss, it ends on top, at the herb */
static void Eighth(void) {
    int killed = 0, there = 0;
    StageID = 5;
    for (int number = 1; number <= 3; number++) {
        Enter(number);
        CHECK(Init(Copy(area)) == 0);
        CheckSounds();
        play_count = 0;
        Restart();
        printf("stage 8: from %d %d %d\n", WalkPosition()[0], WalkPosition()[1], WalkPosition()[2]);
        Steps(30, 0);
        printf("stage 8, layout %d: %d people, plays", number, Humans);
        for (int i = 0; i < play_count; i++) printf(" %d", plays[i]);
        printf("\n");
        CHECK(plays[0] == 105 && Steps(60, UP) > 1000);
        for (int i = 1; i < Humans; i++) there++;
        void *story = StageEvent;
        StageEvent = Event[0] = Event[1] = 0;
        killed += Fight();
        StageEvent = story;
        for (int skip = 0; skip < 2; skip++) {
            skipping = skip;
            tenchu_state[6] = number - 1;
            Restart();
            Steps(20, 0);
            play_count = went = 0;
            answer = CIRCLE;
            AT(0)[0] = -17500, AT(0)[1] = -52000, AT(0)[2] = 145500;
            memcpy((char *)HumanGroup[0] + 0x48, AT(0), 12);
            for (int i = 0; i < 400 && !went; i++) LIFE(0) = 1000, Steps(1, 0);
            answer = START;
            printf("stage 8: at the herb, it plays");
            for (int i = 0; i < play_count; i++) printf(" %d", plays[i]);
            printf("\n");
            CHECK(play_count >= 2 && plays[0] == 37 + character && plays[1] == 110);
            CHECK(went == MAIN && MenuNext(went) == MENU_TO_STAGE && StageID == 6);
            StageID = tenchu_state[5] = 5;
        }
        skipping = 0;
    }
    printf("stage 8: %d of %d can be killed\n", killed, there);
    CHECK(killed > there / 2);
}

/* The ninth mission, which is the stage 6. In the tower is Onikage, who goes away when he is beaten */
static void Ninth(void) {
    enum { ONIKAGE = 0x87 };
    int killed = 0, there = 0;
    StageID = 6;
    for (int number = 1; number <= 3; number++) {
        Enter(number);
        CHECK(Init(Copy(area)) == 0);
        CheckSounds();
        play_count = 0;
        Restart();
        printf("stage 9: from %d %d %d\n", WalkPosition()[0], WalkPosition()[1], WalkPosition()[2]);
        Steps(30, 0);
        printf("stage 9, layout %d: %d people, plays", number, Humans);
        for (int i = 0; i < play_count; i++) printf(" %d", plays[i]);
        printf("\n");
        CHECK(plays[0] == 106 && Steps(60, UP) > 1000);
        for (int i = 1; i < Humans; i++) there++;
        void *story = StageEvent;
        StageEvent = Event[0] = Event[1] = 0;
        killed += Fight();
        StageEvent = story;
        for (int skip = 0; skip < 3; skip++) { /* the last time he wins, and has something to say */
            skipping = skip == 1;
            tenchu_state[6] = number - 1;
            Restart();
            Steps(20, 0);
            play_count = went = 0;
            answer = CIRCLE;
            AT(0)[0] = -1500, AT(0)[1] = -17000, AT(0)[2] = 0; /* the tower */
            memcpy((char *)HumanGroup[0] + 0x48, AT(0), 12);
            Steps(8, 0);
            printf("stage 9: in the tower at %d %d %d, it plays", WalkPosition()[0], WalkPosition()[1], WalkPosition()[2]);
            for (int i = 0; i < play_count; i++) printf(" %d", plays[i]);
            printf("\n");
            CHECK(play_count && plays[0] == 39 + character && Find(ONIKAGE) && LIFE(Find(ONIKAGE)) > 0);
            play_count = 0;
            if (skip == 2) {
                for (int i = 0; i < 3000 && LIFE(0) > 0; i++) { /* until a blow */
                    if (i % 60 == 0) Meet(Find(ONIKAGE), ANGLE(Find(ONIKAGE)), 1200);
                    LIFE(0) = 1, Steps(1, 0);
                }
                for (int i = 0; i < 400 && !play_count; i++) Steps(1, 0);
                printf("stage 9: he wins, life %d, and it plays %d\n", LIFE(0), play_count ? plays[0] : 0);
                CHECK(play_count && plays[0] == 43);
                continue;
            }
            for (int i = 0; i < 100 && !went && Find(ONIKAGE) && LIFE(Find(ONIKAGE)) > 0; i++) {
                LIFE(0) = 1000, LIFE(Find(ONIKAGE)) = 1;
                Meet(Find(ONIKAGE), WalkAngle() + 2048, 900);
                Steps(1, SQUARE);
                for (int step = 0; step < 30 && !went; step++) Steps(1, 0);
            }
            for (int i = 0; i < 600 && !went; i++) LIFE(0) = 1000, Steps(1, 0);
            answer = START;
            printf("stage 9: at the end, it plays");
            for (int i = 0; i < play_count; i++) printf(" %d", plays[i]);
            printf("\n");
            CHECK(play_count && plays[0] == 41 + character);
            CHECK(went == MAIN && MenuNext(went) == MENU_TO_STAGE && StageID == 7);
            StageID = tenchu_state[5] = 6;
        }
        skipping = 0;
    }
    printf("stage 9: %d of %d can be killed\n", killed, there);
    CHECK(killed > there / 2);
}

/* Goes to a place of the stage */
static void Go(int x, int y, int z) {
    AT(0)[0] = x, AT(0)[1] = y, AT(0)[2] = z;
    memcpy((char *)HumanGroup[0] + 0x48, AT(0), 12);
}

/* Beats one of the bosses. Those of the end do not go away with a single blow */
static void Beat(int kind) {
    for (int i = 0; i < 200 && !went && Find(kind) && LIFE(Find(kind)) > 0; i++) {
        LIFE(0) = 1000, LIFE(Find(kind)) = 1;
        Meet(Find(kind), WalkAngle() + 2048, 900);
        Steps(1, SQUARE);
        for (int step = 0; step < 30 && !went; step++) Steps(1, 0);
    }
}

static void Plays(const char *where) {
    printf("stage 10: %s, at %d %d %d, it plays", where, WalkPosition()[0], WalkPosition()[1], WalkPosition()[2]);
    for (int i = 0; i < play_count && i < 64; i++) printf(" %d", plays[i]);
    printf("\n");
}

/* The last mission, which is the stage 7: Onikage, Mei-Oh and the princess. After it come the end of that character, who made the
 * game and the results, from which it is played again or goes to the title */
static void Tenth(void) {
    enum { ONIKAGE = 0x87, MEIOH = 0x88, ENDING = 0x12 };
    int killed = 0, there = 0;
    StageID = 7;
    for (int number = 1; number <= 3; number++) {
        Enter(number);
        CHECK(Init(Copy(area)) == 0);
        CheckSounds();
        play_count = 0;
        Restart();
        Steps(30, 0);
        printf("stage 10, layout %d: %d people, from", number, Humans);
        Plays("");
        CHECK(plays[0] == 107 && Steps(60, UP) > 1000);
        for (int i = 1; i < Humans; i++) there++;
        void *story = StageEvent;
        StageEvent = Event[0] = Event[1] = 0;
        killed += Fight();
        StageEvent = story;
        for (int skip = 0; skip < 2; skip++) {
            skipping = skip;
            tenchu_state[6] = number - 1;
            Restart();
            Steps(20, 0);
            play_count = went = 0;
            answer = CIRCLE;
            Go(0, -20500, 169000);
            Steps(8, 0);
            Plays("Onikage");
            CHECK(Find(ONIKAGE) && plays[0] == 44 + character);
            play_count = 0;
            Beat(ONIKAGE);
            Steps(200, 0);
            Plays("without him");
            CHECK(plays[0] == 46 + character);
            play_count = 0;
            Go(98500, 25000, 51500);
            Steps(8, 0);
            Plays("the princess");
            play_count = 0;
            Go(92000, 51500, 50000);
            Steps(8, 0);
            Plays("Mei-Oh");
            CHECK(Find(MEIOH) && plays[0] == 51 + character);
            play_count = 0;
            Beat(MEIOH);
            for (int i = 0; i < 600 && !went; i++) LIFE(0) = 1000, Steps(1, 0);
            Plays("at the end");
            CHECK(went == ENDING);
            int seen[] = {movies[WALK_END_RIKIMARU], movies[WALK_END_AYAME], movies[WALK_CREDITS]};
            answer = skip ? START : CIRCLE; /* play it again, or leave */
            CHECK(MenuNext(went) == (skip ? MENU_TO_REPLAY : MENU_TO_TITLE));
            CHECK(movies[WALK_END_RIKIMARU] == seen[0] + !character && movies[WALK_END_AYAME] == seen[1] + character && movies[WALK_CREDITS] == seen[2] + 1);
            answer = START;
        }
        skipping = 0;
    }
    printf("stage 10: %d of %d can be killed\n", killed, there);
    CHECK(killed > there / 2);
}

/* The training: whoever comes back, whatever is killed, and the results, from which it goes to the title or again */
static void Training(void) {
    StageID = 8;
    for (int again = 0; again < 2; again++) {
        Enter(1);
        CHECK(Init(Copy(area)) == 0);
        CheckSounds();
        play_count = went = 0;
        tenchu_state[6] = 0; /* as the title: after leaving it is STAGE_LAYOUT_RANDOM */
        Restart();
        Steps(30, 0);
        Plays("training");
        printf("training: %d people\n", Humans - 1);
        CHECK(plays[0] == 108 && Steps(60, UP) > 1000);
        void *story = StageEvent;
        StageEvent = Event[0] = Event[1] = 0;
        int killed = Fight();
        CHECK(killed > (Humans - 1) / 2);
        StageEvent = story;
        Restart();
        Steps(20, 0);
        play_count = 0;
        Go(37500, -12000, 49500);
        answer = again ? START : CIRCLE;
        for (int i = 0; i < 1500 && !went; i++) LIFE(0) = 1000, Steps(1, 0);
        Plays("training, at the end");
        CHECK(went == (again ? MAIN : MENU));
        int to = MenuNext(went);
        printf("training: then %d\n", to);
        CHECK(to == (again ? MENU_TO_REPLAY : MENU_TO_TITLE));
        answer = START;
    }
}

/* The cameras, running everywhere: the player is on the screen, and it does not turn all at once. And WALK_GUARD guards in any difficulty, with somebody locked or not, and WALK_LOCK alone in none */
static void Cameras(void) {
    static const char *const names[WALK_CAMERAS] = {"normal", "follow"};
    int far[WALK_CAMERAS], aside[WALK_CAMERAS];
    for (WalkCameraMode = 0; WalkCameraMode < WALK_CAMERAS; WalkCameraMode++) {
        CHECK(WalkTables(&tables) == 0 && Init(Copy(area)) == 0);
        Restart();
        void *story = StageEvent;
        StageEvent = Event[0] = Event[1] = 0;
        Steps(60, 0);
        int eye[3];
        WalkCamera(eye);
        far[WalkCameraMode] = sqrt((double)(eye[0] - AT(0)[0]) * (eye[0] - AT(0)[0]) + (double)(eye[2] - AT(0)[2]) * (eye[2] - AT(0)[2]));
        int behind = ratan2(eye[0] - AT(0)[0], eye[2] - AT(0)[2]);
        aside[WalkCameraMode] = Folded(behind - ANGLE(0));
        int out_of_it = 0, most = 0, widest = 0, last = behind, whirls = 0;
        srand(1);
        for (int step = 0, pad = 0; step < 3000; step++) {
            if (step % 45 == 0) pad = WalkStick(rand() % 256 - 128, rand() % 256 - 128);
            LIFE(0) = 1000;
            Steps(1, pad);
            WalkCamera(eye);
            int now = ratan2(eye[0] - AT(0)[0], eye[2] - AT(0)[2]), turn = abs(Folded(now - last));
            last = now;
            most = turn > most ? turn : most;
            int away = sqrt((double)(eye[0] - AT(0)[0]) * (eye[0] - AT(0)[0]) + (double)(eye[2] - AT(0)[2]) * (eye[2] - AT(0)[2]));
            widest = away > widest ? away : widest;
            whirls += turn > 300;
            out_of_it += !OnScreen();
        }
        /* comes towards it, for a while: it does not go round */
        Restart();
        StageEvent = Event[0] = Event[1] = 0;
        Steps(60, 0);
        WalkCamera(eye);
        int from = ratan2(eye[0] - AT(0)[0], eye[2] - AT(0)[2]);
        Steps(20, WalkStick(0, 127));
        WalkCamera(eye);
        int round = abs(Folded(ratan2(eye[0] - AT(0)[0], eye[2] - AT(0)[2]) - from));
        WalkStick(0, 0);
        far[WalkCameraMode] = widest;
        printf("camera %s: %d away, %d aside; %d of 3000 steps out of the screen; it turns %d at most, %d times more than 300; %d round when running towards it\n",
               names[WalkCameraMode], far[WalkCameraMode], aside[WalkCameraMode], out_of_it, most, whirls, round);
        CHECK(out_of_it < 150);
        StageEvent = story;
    }
    WalkCameraMode = 0;
    CHECK(WalkTables(&tables) == 0 && Init(Copy(area)) == 0);
    int open = 0;
    for (int level = 0; level < 3; level++) for (int way = 0; way < 3; way++) { /* R; R and L; L, looking at it */
        int parried = 0, hurt = 0;
        ((u_char *)tenchu_state)[0x58] = level;
        for (int n = 1; n < Humans; n++) {
            Restart();
            if (LIFE(n) < 0 || (HumanGroup[n][0] & 0xF0) >= 0x90 || !LockOn(n, 1500)) continue;
            if (way == 2) locking = 0;
            for (int step = 0, last = 0; step < 300 && (way == 2 || WalkLocked() == n) && Away(n) < 3000; step++) {
                int life = LIFE(0);
                thrown_at = 0;
                if (way == 2 && WalkMotion() == 0x501) ANGLE(0) = BearingTo(n);
                Steps(1, WalkStick(0, 0) | (way ? WALK_GUARD : 0));
                hurt += !thrown_at && LIFE(0) < life;
                parried += WalkMotion() == 0x500 && last != 0x500;
                if (WalkMotion() == 0x500 && last != 0x500) CHECK(WalkRumble() > 0); /* it is felt */
                last = WalkMotion();
            }
        }
        printf("guard, at level %d, %s: at rest it parries %d and is hurt %d times\n", level, way == 0 ? "R" : way == 1 ? "R+L" : "L", parried, hurt);
        CHECK(way ? parried > 5 && hurt * 3 < open : parried == 0 && hurt > 5); /* some come from a side */
        if (!way) open = hurt;
    }
    ((u_char *)tenchu_state)[0x58] = 1;
}

/* Looking around with nobody locked, the camera goes up or down with the stick, and the other way when it is inverted; to the sides it is the same */
static void Inverted(void) {
    int seen[2][2], turn[2][2];
    for (WalkInvertCamera = 0; WalkInvertCamera < 2; WalkInvertCamera++) for (int down = 0; down < 2; down++) {
        int eye[3];
        Restart();
        Steps(20, 0);
        Steps(12, WALK_LOCK | WalkStick(40, down ? 128 : -128));
        CHECK(WalkLocked() < 0);
        const short *m = WalkCamera(eye);
        seen[WalkInvertCamera][down] = m[7]; /* how much the camera looks down */
        turn[WalkInvertCamera][down] = m[2];
        WalkStick(0, 0);
    }
    WalkInvertCamera = 0;
    printf("camera: looking up %d and down %d; inverted, %d and %d\n", seen[0][0], seen[0][1], seen[1][0], seen[1][1]);
    CHECK(abs(seen[0][0] - seen[0][1]) > 300 && abs(seen[0][0] - seen[1][1]) < 40 && abs(seen[0][1] - seen[1][0]) < 40);
}

/* With L the blade goes down, little by little, as in the parry, and back when it is let go, with the hand of Rikimaru as high; Ayame crosses hers before her face */
static void Guarding(void) {
    double most = 0, last = 0, at[3], hand[3], other[3];
    int n = 1;
    for (; n < Humans; n++) { /* one that makes the player draw it */
        Restart();
        if (LIFE(n) < 0 || (HumanGroup[n][0] & 0xF0) >= 0x90 || !LockOn(n, 2500)) continue;
        for (int step = 0; step < 90 && WalkMotion() != 0x501; step++) Steps(1, WalkStick(0, 0) | WALK_LOCK);
        if (WalkMotion() == 0x501) break;
    }
    CHECK(n < Humans);
    for (int i = 1; i < Humans; i++) LIFE(i) = 0; /* so that nobody comes */
    locking = 0;
    for (int part = 0; part < 3; part++) for (int step = 0; step < 14; step++) {
        Steps(1, part == 1 ? WALK_GUARD : 0);
        CHECK(WalkMotion() == 0x501);
        Pose();
        at[part] = SwordUp(), hand[part] = place[1][1] - place[13][1], other[part] = place[1][1] - place[14][1];
        if (part + step > 0 && fabs(at[part] - last) > most) most = fabs(at[part] - last);
        last = at[part];
    }
    printf("guard: the sword is %d over the head, %d with L, and then %d; at most %d in a step\n", (int)at[0], (int)at[1], (int)at[2], (int)most);
    CHECK(fabs(at[2] - at[0]) < 60 && most < 300);
    printf("guard: the hands are at %d and %d, with L at %d and %d\n", (int)hand[0], (int)other[0], (int)hand[1], (int)other[1]);
    if (character) CHECK(fabs(hand[1] - hand[0]) < 60 && other[1] > other[0] + 50 && other[1] < other[0] + 200); /* Ayame raises that one half as much as in a parry, 273 */
    else CHECK(at[1] < at[0] - 250 && fabs(hand[1] - hand[0]) < 60);
    for (int locks = 0; locks < 2; locks++) for (int way = 0; way < 4; way++) { /* and it does not move, with the stick to any side; without L it does */
        int far[2] = {0};
        for (int still = 0; still < 2; still++) {
            Restart();
            for (int i = 1; i < Humans; i++) if (i != n) LIFE(i) = 0;
            if (locks) CHECK(LockOn(n, 2500)); else locking = 0;
            for (int step = 0; step < 14; step++) {
                const int *now = WalkPosition();
                int x = now[0], z = now[2];
                Steps(1, WalkStick(way == 0 ? 128 : way == 1 ? -128 : 0, way == 2 ? 128 : way == 3 ? -128 : 0) | still * WALK_GUARD | locks * WALK_LOCK);
                now = WalkPosition();
                if (step >= 8) far[still] += sqrt((double)(now[0] - x) * (now[0] - x) + (double)(now[2] - z) * (now[2] - z));
            }
        }
        printf("guard: %d in 6 steps, %d with L%s\n", far[0], far[1], locks ? ", locked" : "");
        CHECK(far[0] > 100 && far[1] == 0);
    }
    WalkStick(0, 0), locking = 0;
}

/* Who dies by fire burns and is gone, for good; who dies otherwise stays, unless it is on a floor that burns; and the bosses always stay */
static void Fires(void) {
    extern int ReqItemUse(void *), GetAreaMapLevel(void *map, int x, int y, int z, int step);
    extern void *GlobalAreaMap, *VISIBLE_CHARACTERS_ON_STAGE_[];
    extern short VISIBLE_ENEMIES_, FieldAttrib;
    extern short SetNowMotion(void *, int, int);
    static const int stages[] = {0, 9, 6}; /* the last two have such a floor, or may */
    int count[3][2] = {{0}}, bosses = 0, floors = 0, stays = 0;
    for (int k = 0; k < 3; k++) {
        int hot[3] = {0}, found = 0;
        StageID = stages[k];
        Enter(1);
        CHECK(WalkTables(&tables) == 0 && Init(Copy(area)) == 0);
        for (int n = 1; n < 40; n++) for (int kind = 0; kind < 3; kind++) { /* a sword, a flame, and that floor */
            Restart();
            StageEvent = Event[0] = Event[1] = 0;
            if (n >= Humans) { n = 40; break; }
            if (LIFE(n) <= 0) continue;
            for (int x = -80000; kind == 2 && !found && x < 80000; x += 700) for (int z = -80000; z < 80000 && !found; z += 700) {
                int level = GetAreaMapLevel(GlobalAreaMap, x, 0, z, 1);
                if (level != (int)0x80000000 && (FieldAttrib & 0x100)) hot[0] = x, hot[1] = level, hot[2] = z, found = 1, floors++;
            }
            if (kind == 2 && !found) continue;
            void *who = HumanGroup[n];
            int boss = (HumanGroup[n][0] & 0xF0) == 0x80, drawn = 0, before = 0;
            if (kind == 2) memcpy(AT(n), hot, sizeof(hot));
            Meet(n, ANGLE(n), 2500);
            GameClock = 29; /* the next time that those around wake up */
            Steps(2, 0);
            if (HumanGroup[n][2] & 0x80) continue; /* that one did not */
            if (kind == 1) {
                struct { int type; void *user; int start[4], end[4]; } flame = {0x16, HumanGroup[0]};
                LIFE(n) = 1;
                for (int tries = 0; tries < 60 && LIFE(n) > 0; tries++) {
                    memcpy(flame.start, AT(n), 12), flame.start[1] -= 800, memcpy(flame.end, flame.start, 12);
                    if (tries % 5 == 0) ReqItemUse(&flame);
                    LIFE(0) = 1000;
                    Steps(1, 0);
                }
                if (LIFE(n) != 0) continue;
            } else LIFE(n) = 0, SetNowMotion(who, 0x1100, 1);
            for (int step = 0; step < 400; step++) {
                LIFE(0) = 1000;
                Steps(1, 0);
                CHECK(n < Humans && HumanGroup[n] == who && LIFE(n) == 0); /* still there for the game */
                int seen = 0;
                for (int i = 0; i < VISIBLE_ENEMIES_; i++) seen |= VISIBLE_CHARACTERS_ON_STAGE_[i] == who;
                if (step < 30) before += seen;
                if (step >= 300) drawn += seen;
            }
            if (!before) continue;
            if (boss) { bosses++; CHECK(drawn > 0); }
            else if (kind == 0) stays += drawn > 0, count[0][1]++;
            else CHECK(drawn == 0);
            if (boss) continue;
            count[kind][0]++;
        }
    }
    printf("fire: %d dead by something else stay; %d by fire and %d on one of %d burning floors are gone; %d bosses stay\n", stays, count[1][0], count[2][0], floors, bosses);
    CHECK(stays > 5 && stays * 10 >= count[0][1] * 9 && count[2][0] > 5 && count[1][0] > 5);
}

/* Who goes into what is solid, in all of the stages: chased, and running anywhere */
static void Crossings(void) {
    extern int GetAreaMapLevel(void *map, int x, int y, int z, int step);
    extern void *GlobalAreaMap;
    static const int stages[] = {0, 1, 2, 9, 10, 3, 4, 5, 6, 7};
    for (int k = 0; k < 10; k++) {
        StageID = stages[k];
        Enter(1);
        CHECK(Init(Copy(area)) == 0);
        int entered[2] = {0}, inside[2] = {0}, was[64] = {0}, seen = 0, people = Humans;
        srand(1);
        for (int turn = 0; turn < 6; turn++) {
            Restart();
            StageEvent = Event[0] = Event[1] = 0;
            memset(was, 0, sizeof(was));
            Steps(5, 0);
            int pad = 0;
            for (int step = 0; step < 400; step++) {
                if (step % 80 == 0) Meet(1 + rand() % (Humans - 1), rand() & 4095, 1500);
                if (step % 40 == 0) pad = WalkStick(rand() % 256 - 128, rand() % 256 - 128);
                LIFE(0) = 1000;
                Steps(1, pad);
                for (int i = 0; i < Humans && i < 64; i++) {
                    if (LIFE(i) <= 0 || HumanGroup[i][1] == 17 || step % 80 < 2) { was[i] = 1; continue; } /* put there */
                    const int *at = AT(i);
                    int now = GetAreaMapLevel(GlobalAreaMap, at[0], at[1], at[2], 1 /* AREA_LEVEL_STEP_DOWN */) == (int)0x80000000; /* LEVEL_NONE */
                    if (now && !was[i]) {
                        if (entered[i > 0]++ < 3) printf("  stage %d: %d, of kind %x, status %d, motion %x, into something at %d %d %d\n", stages[k] + 1, i, HumanGroup[i][0], HumanGroup[i][1], i ? 0 : WalkMotion(), at[0], at[1], at[2]);
                    }
                    inside[i > 0] += now;
                    was[i] = now;
                    seen++;
                }
            }
        }
        WalkStick(0, 0);
        printf("stage %d: %d people, %d places: the player goes into something solid %d times (%d steps), the others %d (%d)\n", stages[k] + 1, people, seen, entered[0], inside[0], entered[1], inside[1]);
    }
}

/* The text in Japanese before each mission, with these voices: its last column can be read before the voice ends, but not long before */
extern short StageScrollAdj[4][11], BriefingLimit[4][11];
static void CheckBriefings(void) {
    int before = StageID;
    for (StageID = 0; StageID < 11; StageID++) {
        char name[24];
        if (StageID == 8) continue; /* the training */
        sprintf(name, "menu/mojo%d.tim", StageID + 1);
        MotionFile voice = Load("mono/90.adpcm"), image = Load(name);
        double lasts = voice.size * 2 / 22050.0;
        int wide = ((unsigned short *)image.data)[30]; /* after the palette */
        CHECK(wide >= 40 && wide <= 96);
        for (int language = 0; language < 4; language++) {
            double last = (BriefingLimit[language][StageID] + (8 * wide + 40) * 256.0 / StageScrollAdj[language][StageID]) / 30;
            CHECK(last > lasts * 0.8 && last < lasts);
        }
        free(voice.data), free(image.data);
    }
    StageID = before;
    printf("walk: the text before each mission goes with the voices %s\n", voice_names[WalkVoices]);
}

int main(int argc, char **argv) {
    setvbuf(stdout, 0, 2, 0);
    enum { READY = 10 };
    static const int missions[READY] = {0, 1, 2, 9, 10, 3, 4, 5, 6, 7};
    CHECK(argc >= 4 && argc <= 6);
    CHECK(WalkVoices == WALK_VOICES_JAPANESE); /* as it starts */
    if (argc == 6) WalkLanguage = argv[5][0] - '0', WalkVoices = argv[5][1] - '0';
    folder = argv[1];
    who = argv[2];
    character = who[0] == 'A';
    WalkSystem system = {Open, Read, Frame, Play, Glyph, Pad, Playing, Movie, Process, Card};
    WalkSetup(&system);
    CHECK(MenuVolume(0) >= 64); /* the opening is heard, and comes before anything else */
    CHECK(!WalkInvincible); /* L+R+Start changes it, in main.c */
    MenuState();
    answer = START;
    static const u_char loadout[20] = {255, 10, 5, 2, 3, 3, 3, 3, [11] = 1, [16] = 1};
    memcpy(tenchu_state + 7, loadout, sizeof(loadout));
    if (argc >= 5 && argv[4][0] == 'r') { /* the screen of the VMU in all of them */
        Enter(1);
        CHECK(WalkTables(&tables) == 0);
        for (int i = 0; i < READY; i++) {
            StageID = missions[i];
            Enter(1);
            CHECK(Init(Copy(area)) == 0);
            Radars(1);
        }
        return 0;
    }
    if (argc >= 5 && argv[4][0] == '2') {
        Enter(1);
        CHECK(WalkTables(&tables) == 0);
        StageID = 1;
        Second();
        return 0;
    }
    if (argc >= 5 && argv[4][0] == '4') {
        Enter(1);
        CHECK(WalkTables(&tables) == 0);
        Fourth();
        return 0;
    }
    if (argc >= 5 && argv[4][0] == '5') {
        Enter(1);
        CHECK(WalkTables(&tables) == 0);
        Fifth();
        return 0;
    }
    if (argc >= 5 && argv[4][0] == '6') {
        Enter(1);
        CHECK(WalkTables(&tables) == 0);
        Sixth();
        return 0;
    }
    if (argc >= 5 && argv[4][0] == '7') {
        Enter(1);
        CHECK(WalkTables(&tables) == 0);
        Seventh();
        return 0;
    }
    if (argc >= 5 && argv[4][0] == '8') {
        Enter(1);
        CHECK(WalkTables(&tables) == 0);
        Eighth();
        return 0;
    }
    if (argc >= 5 && argv[4][0] == '9') {
        Enter(1);
        CHECK(WalkTables(&tables) == 0);
        Ninth();
        return 0;
    }
    if (argc >= 5 && argv[4][0] == 't') {
        Enter(1);
        CHECK(WalkTables(&tables) == 0);
        Tenth();
        return 0;
    }
    if (argc >= 5 && strchr("egwf", argv[4][0])) { /* the training, the cameras with the guard, the walls, and the fire */
        Enter(1);
        CHECK(WalkTables(&tables) == 0);
        if (argv[4][0] == 'e') Training();
        if (argv[4][0] == 'w') Crossings();
        if (argv[4][0] == 'g') Cameras(), Inverted(), Guarding();
        if (argv[4][0] == 'f') Fires();
        return 0;
    }
    if (argc >= 5 && argv[4][0] == '3') {
        Enter(1);
        CHECK(WalkTables(&tables) == 0);
        Third();
        return 0;
    }
    Enter(argv[3][0] - '0');
    if (argc >= 5 && argv[4][0] == '0') { /* as main.c: the title, before anything of the stage */
        CHECK(WalkTables(&tables) == 0);
    CheckBriefings();
        answer = CIRCLE;
        int language = WalkLanguage, voices = WalkVoices;
        enum { W = WAITS, ENTER = CIRCLE };
        static const unsigned options[] = {W, CIRCLE, DOWN, DOWN, DOWN, ENTER, W, W,
            DOWN, ENTER, W, DOWN, CIRCLE, W, /* difficult */
            DOWN, ENTER, W, DOWN, CIRCLE, W, /* mono */
            DOWN, ENTER, W, LEFT, LEFT, DOWN, RIGHT, CIRCLE, W, /* the music lower */
            DOWN, ENTER, W, RIGHT, CIRCLE, CROSS, W, /* hears one */
            RIGHT, ENTER, W, LEFT, DOWN, RIGHT, CROSS, W, /* another language, and other voices */
            UP, UP, UP, ENTER, W, DOWN, CIRCLE, W, /* no vibration */
            UP, ENTER, W, CIRCLE, DOWN, RIGHT, DOWN, RIGHT, DOWN, CIRCLE, CROSS, CROSS, W, /* tank, the camera that follows, and upside down, and sees the buttons */
            DOWN, DOWN, ENTER, W, DOWN, CIRCLE, W, W, CIRCLE, W, CROSS, W, /* and saves it */
            CROSS, W, W, W, 0};
        const u_char *state = (const u_char *)tenchu_state;
        play_count = 0;
        script = options;
        MenuTitle();
        printf("options: %d %d %d %d %d, control %d, camera %d, language %d, voices %d, %d times saved, %d left\n", state[0x58], state[0x59], state[0x5a],
               state[0x5b], state[0x5d], WalkTank, WalkCameraMode, WalkLanguage, WalkVoices, saves, *script != 0);
        CHECK(!*script && WalkTank == 1 && WalkInvertCamera == 1 && WalkCameraMode == WALK_CAMERA_FOLLOW && WalkLanguage == (language + WALK_LANGUAGES - 1) % WALK_LANGUAGES);
        CHECK(WalkVoices == (voices + 1) % WALK_VOICES);
        CHECK(state[0x58] == 2 && state[0x59] == 0 && state[0x5a] == 82 && state[0x5d] == 0);
        CHECK(MenuMono() && MenuVolume(0) == state[0x5a] && MenuVolume(1) == state[0x5b]);
        CHECK(saves == 2 && play_count > 1); /* asked for, and when it leaves the options */
        Cards(language, voices);
        *(int *)tenchu_state = 0; /* as when it starts */
        MenuState();
        CHECK(standing > 100);
        answer = START;
    }
    CHECK(Init(Copy(area)) == 0);
    CheckSounds();
    if (argc >= 5 && argv[4][0] != 'c') { /* only the story */
        if (argv[4][0] == '0') Story(0), Story(1), Screens(), Again();
        skipping = 0;
        srand(argv[4][0]);
        CheckStories();
        return 0;
    }
    StageEvent = Event[0] = Event[1] = 0;
    if (argc >= 5) { /* only the controls */
        Tank();
        Crouches();
        Banks();
        Analog();
        Free();
        Shoulders();
        Gestures();
        Locks();
        Map();
        return 0;
    }
    Doors();
    srand(1); /* what follows depends on the luck: as if this had not been here */
    int seen = 0, actors = 3;
    for (const short *at = layout.data; at < (short *)layout.data + 30 * 68; at += 68)
        seen += *at != -1, actors -= *at == 0x80 || *at == 0x81 || *at == 0x96;
    CHECK(seen > 15 && Humans == seen + 1 + actors);
    for (int item = 0; item < 25; item++) {
        static const u_char effects[25] = {[1] = HITS, [3] = HEALS, [4] = HITS, [15] = HITS, [16] = COMES, [20] = HITS, [21] = HITS};
        int effect = Use(item);
        for (int n = 1; n < 5 && (effect & effects[item]) != effects[item]; n++) effect = Use(item); /* 15 misses one in six */
        if ((effect & effects[item]) != effects[item]) printf("item %d: %d\n", item, effect), exit(1);
    }
    CHECK(Fight() >= seen - 2); /* some run away after hitting */
    int enemies, front[2], back[2], paths, walkers;
    Patrol(&paths, &walkers);
    printf("walk: %d of %d patrol\n", walkers, paths);
    Provoke(0, &enemies, &front[0], &front[1]);
    Provoke(2048, &enemies, &back[0], &back[1]);
    printf("walk: of %d, %d see and %d hurt whoever is in front; %d and %d from behind\n", enemies, front[0], front[1],
           back[0], back[1]);
    CHECK(paths > 5 && walkers == paths);
    CHECK(front[0] > enemies * 3 / 4 && front[1] > enemies / 4 && back[0] == 0);
    Restart();

    CHECK(Steps(60, 0) == 0);
    int angle = WalkAngle(), walked = Steps(60, UP);
    CHECK(walked > 1000 && WalkMotion() == 0x600);
    Steps(5, 0);
    CHECK(Steps(60, 0) == 0);
    CHECK(Steps(60, DOWN) > 500);
    Steps(30, 0);
    CHECK(Steps(20, RIGHT) < 100 && WalkAngle() != angle);

    CHECK(WalkStick(0, 0) == 0 && WalkStick(35, 0) == 0 && WalkStick(0, -128) == UP && WalkStick(35, 0) == RIGHT);
    CHECK(WalkStick(30, 0) == 0 && WalkStick(35, 0) == 0); /* it presses farther out than it releases */
    CHECK(WalkStick(-128, 10) == LEFT && WalkStick(20, 127) == DOWN && WalkStick(90, -90) == (UP | RIGHT));
    WalkStick(0, 0);
    Tank();
    Crouches();
    Banks();
    Analog();
    Free();
    Shoulders();
    Gestures();
    Locks();
    Map();

    DOES(0x607, 0, UP, 0, UP);
    DOES(0x604, 0, DOWN, 0, DOWN);
    DOES(0xb00, CIRCLE, CIRCLE);
    DOES(0xb01, CIRCLE | UP, CIRCLE, CIRCLE | UP);
    Steps(30, 0);
    CHECK(WalkMotion() == 0x501); /* stands up again */
    DOES(0xb05, CIRCLE, CIRCLE, CIRCLE | UP, CIRCLE, CIRCLE | UP);
    DOES(0xb06, CIRCLE, CIRCLE, CIRCLE | DOWN, CIRCLE, CIRCLE | DOWN);
    DOES(0xb09, CIRCLE, CIRCLE, CIRCLE | CROSS);
    DOES(0x907, 0, DOWN, UP, UP | CROSS);
    DOES(0x902, UP, UP, UP | CROSS);
    DOES(0x700, 0, SQUARE);
    Steps(60, 0);
    CHECK(WalkMotion() == 0x501);
    DOES(0x706, 0, RIGHT | SQUARE);
    DOES(0x709, 0, LEFT | SQUARE);
    DOES(0x712, 0, UP, DOWN, DOWN | SQUARE);
    DOES(0x70c, CIRCLE, CIRCLE, CIRCLE | SQUARE);
    DOES(0x70d, 0, UP, 0, UP | SQUARE);
    Triggers();
    Swapped();
    Looks();
    Centres();
    Hud();
    Restart();
    int slashes = 0; /* pressing all the time chains them */
    for (int i = 0; i < 200; i++, Steps(1, i & 1 ? SQUARE : 0)) slashes |= 1 << (WalkMotion() - 0x700 & 31);
    CHECK((slashes & 0x13) == 0x13);
    DOES(0x900, 0, CROSS);
    int top = 0;
    for (int i = 0; i < 90; i++, Steps(1, 0)) if (WalkPosition()[1] < top) top = WalkPosition()[1];
    CHECK(top < -500 && WalkPosition()[1] == 0 && WalkMotion() == 0x501); /* up, and down */
    printf("walk: jumps %d high\n", -top);
    Restart();

    int motions[32] = {0}, reached[2][3] = {{0}}, pad = 0;
    srand(1);
    for (int n = 0; n < 100000; n++) {
        if (n % 40 == 0 && n < 50000) pad = rand() % 4 ? UP | (rand() % 3 == 0) * (rand() & 1 ? LEFT : RIGHT) : rand() & 0xF000;
        if (n % 40 == 20) pad = (pad & 0xF000) | (rand() % 3 ? 0 : CROSS) | (rand() % 4 ? 0 : CIRCLE);
        if (n % 7 == 0) pad ^= rand() % 3 ? 0 : SQUARE;
        pad &= ~(TRIANGLE | NEXT);
        if (n % 50 < 4) pad |= n % 100 < 50 ? NEXT : TRIANGLE;
        if (n >= 50000 && n % 10 == 0) pad = (pad & 0xFFF) | WalkStick(rand() % 256 - 128, rand() % 3 ? -(rand() % 129) : rand() % 128);
        Steps(1, pad | (n / 300 % 3 == 1) * WALK_LOCK | (n / 700 % 4 == 1) * SELECT);
        const int *at = WalkPosition();
        CHECK(abs(at[0]) < 100000 && abs(at[2]) < 100000 && at[1] < 30000 && at[1] > -30000);
        motions[WalkMotion() >> 8 & 31]++;
        for (int k = 0; k < 3; k++) {
            if (at[k] < reached[0][k]) reached[0][k] = at[k];
            if (at[k] > reached[1][k]) reached[1][k] = at[k];
        }
    }
    WalkStick(0, 0);
    printf("walk: x %d..%d, y %d..%d, z %d..%d; steps by kind of motion:", reached[0][0], reached[1][0],
           reached[0][1], reached[1][1], reached[0][2], reached[1][2]);
    for (int i = 0; i < 18; i++) printf(" %d", motions[i]);
    printf("\nwalk: at most %d objects and %d primitives of effects", most_objects, most_packets);

    int kinds = 0, sounds = 0;
    for (int i = 0; i < 128 * 16; i++) kinds += played[i] != 0, sounds += played[i];
    printf("\nwalk: %d sounds of %d kinds, and %d that the bank does not have", sounds, kinds, silent);
    CHECK(played[0x11] && played[0x12] && played[0x19] && played[0x37]); /* steps, the landing and blood */
    CHECK(kinds > 30);

    Restart(); /* Init() frees the motions, which the dog may be using */
    int rejected = 0;
    for (int n = 0; n < 1000; n++) {
        MotionFile map = Copy(area);
        u_char *bytes = map.data;
        unsigned at = (unsigned)rand() % (n & 1 ? 2048 : map.size - 1);
        bytes[at] = rand();
        bytes[at + 1] = rand();
        if (n % 7 == 0) {
            MotionFile whole = map;
            whole.size = (unsigned)rand() % map.size;
            map = Copy(whole);
            free(bytes);
        }
        if (Init(map) < 0) rejected++;
        else for (int i = 0; i < 8; i++) Steps(25, UP | (i & 1 ? LEFT : 0));
        free(map.data);
    }
    printf("\nwalk: 1000 corrupted area maps, %d rejected\n", rejected);
}
