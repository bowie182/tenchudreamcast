/* The mission editor (src/trial.c) on the PC, with the stand-ins of test_walk.c: test_trial DATA MODEL PART, where PART is m and n for the missions of
 * the disc, c for missions that are not
 * right, s for its screens, t for the title, the editor, and the title again, e to make one from nothing, r to start one after another, or v0 to v3 for that with no VMU, a full one, one that comes and goes, and winning. With 32 bits, as the console */
#define main walk_main
#define LoadImage WalkLoadImage
#include "test_walk.c"
#undef main
#undef CHECK
#define CHECK(x) ((x) ? (void)0 : (printf("%s:%d: %s\n", __FILE__, __LINE__, #x), abort())) /* with where it was */
#undef LoadImage

extern int WalkTrial, WalkPlaying;
extern void RunTrial(void), TrialSetupAppearance(int character, short theme);
extern void SetupTrialMission(short character, short mode), __real_RunMissionEditor(void);
extern short RunTrialMission(short character), TrialRemainingEnemies;
extern int TrialPack(const u_char *in, int size, u_char *out), TrialUnpack(const u_char *in, int length, u_char *out, int size), TrialCheck(const void *mission);
extern unsigned CalculateTrialMissionChecksum(void);
extern u_char TrialMission[7484], TrialEditorMap[2048];
enum { MISSION = 7484 };

/* What is in the VRAM: whether something was written to each of its places, and that it fits */
static u_char written[512][1024];
static int erased;
int LoadImage(const short *at, const unsigned short *pixels) {
    CHECK(at[0] >= 0 && at[2] > 0 && at[0] + at[2] <= 1024 && at[1] >= 0 && at[3] > 0 && at[1] + at[3] <= 512);
    int closing = at[0] == 960 && at[1] == 256 && at[2] == 64 && at[3] == 256; /* the screen of the card, which leaves nothing there */
    for (int y = 0; y < at[3]; y++) memset(&written[at[1] + y][at[0]], !closing, at[2]);
    if (closing) erased = 1;
    return pixels[at[2] * at[3] - 1];
}

/* The map: its sizes are right, and it is freed by whoever takes it */
static MotionFile shown_map;
static int shown_props, stages;
static void ShowThat(const MotionFile *map, const WalkProp *props, int count) {
    free(shown_map.data);
    shown_map = (MotionFile){0};
    shown_props = 0;
    if (!map) return;
    stages++;
    shown_map = *map;
    shown_props = count;
    CHECK(count >= 0 && count <= 64);
    const u_char *base = (u_char *)map->data + 8;
    const short *piece = (short *)base;
    CHECK(((short *)map->data)[2] == 64);
    int quads = 0;
    for (int i = 0; i < 64; i++, piece += 8) {
        const int *object = (int *)(base + *(int *)(piece + 6) + 12);
        CHECK((char *)object + object[4] + object[5] * 44 <= (char *)map->data + map->size && object[1] < 65536);
        for (int j = 0; j < object[5]; j++) {
            const u_char *quad = (u_char *)object + object[4] + j * 44;
            CHECK(quad[3] == 0x3D && quad[1] == 10 && quad[0] == 12);
            for (int k = 0; k < 4; k++) CHECK(((short *)(quad + 36))[k] >= 0 && ((short *)(quad + 36))[k] < object[1]);
        }
        quads += object[5];
    }
    for (int i = 0; i < count; i++) CHECK(props[i].model && props[i].model->pieces == 1 && props[i].place);
    CHECK(quads > 100);
}

/* The pad of a mission, which is not that of the screens: it walks around */
static char part, vmu_state;
static const unsigned *scripted, *again;
static int steps, last_step = 1500, dies;
/* He is by the lord, the princess by the way out, or the enemies are dead */
static int wins, wins_it;
static void Win(void) {
    int objective = TrialMission[4] & 7;
    int *who = AT(objective == 3 ? 2 : 0), *to = AT(1);
    wins++;
    if (objective == 1 || objective == 2) for (int i = 1; i < Humans; i++) LIFE(i) = 0;
    else who[0] = to[0] + 1000, who[1] = to[1], who[2] = to[2];
}
static int leaves; /* gives up, from the pause */
extern unsigned SystemFlag;
extern void LeavePause(void);
static unsigned PlayPad(void) {
    steps++;
    if (part == 'r' && leaves) {
        int paused = SystemFlag & 4 /* SYSFLAG_PAUSE */;
        CHECK(steps < 400); /* it did not leave */
        return steps < 40 || steps % 16 > 8 ? 0 : paused ? 0x900 /* select and Start */ : START;
    }
    if (part == 'r' && wins_it && steps == 60) Win();
    if (part == 'r' && !wins_it && steps > last_step) LeavePause(); /* and gives up when it was already lost */
    if (part == 'v') { /* the pause too, and to leave from there; when it goes on, somebody kills him */
        if (vmu_state == '3' && steps % 100 == 99 && steps < 1200) Win();
        else if (steps % 250 == 249) LIFE(0) = 0;
        return vmu_state == '3' || steps % 16 < 14 ? 0 : steps % 250 < 100 ? 1 << rand() % 16 : steps % 32 < 16 ? START : CIRCLE;
    }
    if (steps >= last_step && dies) LIFE(0) = 0;
    if ((part == 's' || part == 'e') && steps % 300 == 299) LIFE(0) = 0;
    return steps % 90 < 60 ? UP | (steps / 90 % 3 == 0 ? LEFT : 0) | (steps % 200 == 0 ? SQUARE : 0) : 0;
}

/* The pause of a mission reads the other one, and on the console they are the same */
extern unsigned SystemFlag;
static unsigned ScreenPad(void) { /* what the console knows does not change until the next frame */
    static int last = -1, calls;
    static unsigned pad;
    calls = last == frames ? calls + 1 : 0;
    CHECK(calls < 1000);
    if (last != frames) pad = (part == 'v' || part == 'r') && SystemFlag & 4 /* SYSFLAG_PAUSE */ ? PlayPad() : Pad();
    last = frames;
    return pad;
}

static int Key(void) { /* while the script waits in the name */
    static const char *typed = "zx\b9";
    static int last;
    if (part != 'e' || script - scripted < 13 || script - scripted > 14 || last == frames || !*typed) return 0;
    last = frames;
    return *typed++;
}

/* The VMU: more files than one, and the game of test_walk.c */
static struct { char name[13], title[33]; u_char bytes[8192]; int size; } vmu[20];
static int vmu_files, vmu_full, vmu_there = 1, tried[8];
static int TrialCard(int operation, void *data, int size) {
    static int left, result;
    WalkCardFile *file = data;
    WalkCardList *list = data;
    int i;
    if (operation == WALK_CARD_PRESENT) return vmu_there;
    if (operation == WALK_CARD_WAIT) return left-- > 0 ? WALK_CARD_BUSY : result;
    if (operation <= WALK_CARD_LOAD) return inserted = vmu_there, Card(operation, data, size);
    tried[operation]++;
    left = 3;
    result = WALK_CARD_NONE;
    if (!vmu_there) return WALK_CARD_BUSY;
    result = WALK_CARD_DONE;
    if (operation == WALK_CARD_LIST) {
        CHECK(size == sizeof(*list));
        for (list->count = i = 0; i < vmu_files && list->count < WALK_CARD_FILES; i++) strcpy(list->names[list->count++], vmu[i].name);
        return WALK_CARD_BUSY;
    }
    CHECK(size == sizeof(*file));
    for (i = 0; i < vmu_files && strcmp(vmu[i].name, file->name); i++);
    if (operation == WALK_CARD_WRITE) {
        CHECK(strlen(file->name) == 9 && file->name[0] == 'T' && file->name[1] == 'M' && file->size > 0 && file->size <= (int)sizeof(vmu[i].bytes));
        if (vmu_full) return result = WALK_CARD_FULL, WALK_CARD_BUSY;
        CHECK(i < 20);
        vmu_files += i == vmu_files;
        strcpy(vmu[i].name, file->name), strcpy(vmu[i].title, file->title);
        memcpy(vmu[i].bytes, file->bytes, vmu[i].size = file->size);
    } else if (i == vmu_files) result = WALK_CARD_EMPTY;
    else if (operation == WALK_CARD_READ) {
        CHECK(file->size >= vmu[i].size);
        memcpy(file->bytes, vmu[i].bytes, file->size = vmu[i].size);
    } else vmu[i] = vmu[--vmu_files];
    return WALK_CARD_BUSY;
}

/* Its screens, with buttons by chance, until there have been so many frames */
static void *stop[5];
static int most_frames = 20000, no_player;
static void TrialFrame(void) {
    frames++;
    if ((frames > most_frames && (part == 's' || part == 'v')) || (part == 'e' && !*script)) {
        CHECK(part != 'e'); /* it has to end by itself */
        __builtin_longjmp(stop, 1);
    }
    if (part == 'v' && script && !*script) script = again;
    if (vmu_state == '2' && frames % 397 == 0) vmu_there = rand() % 3 != 0, vmu_full = rand() % 2;
    if (!WalkMenu) { /* as main.c, also in the preview of the editor, where there is no player */
        unsigned char lcd[WALK_LCD_BYTES];
        const int *at = WalkPosition();
        no_player += !at;
        if (at) CHECK(abs(at[0]) < 1 << 20 && abs(at[2]) < 1 << 20);
        WalkRadar(lcd);
    }
    CheckDrawing();
}
static void Missions(void) {
    int largest = 0;
    for (int preset = part == 'n'; preset < 16; preset += 2) {
        char name[24];
        sprintf(name, "menu/preset%d.msn", preset);
        MotionFile file = Load(name);
        static u_char bytes[2 * MISSION], back[MISSION];
        CHECK(file.size >= MISSION);
        memcpy(TrialMission, file.data, MISSION);
        CHECK(TrialCheck(TrialMission) == 0);
        CHECK((*(unsigned *)TrialMission == CalculateTrialMissionChecksum()) == (preset != 5)); /* it was changed after that, and nobody looks */
        int size = TrialPack(TrialMission, MISSION, bytes);
        CHECK(TrialUnpack(bytes, size, back, MISSION) == 0 && !memcmp(back, TrialMission, MISSION));
        largest = size > largest ? size : largest;
        SetupTrialMission(character, 1);
        CHECK(Humans > 1 && HumanGroup[0] == StagePlayer && shown_map.data);
        CHECK(!memcmp(TrialEditorMap, TrialMission + 0xEC, 2048)); /* nothing of them is not right */
        steps = 0, dies = 1, last_step = 700;
        int humans = Humans, props = shown_props, result = RunTrialMission(character);
        printf("mission %d: theme %d, objective %d, %d people, %d ornaments, %d bytes in the VMU, ends with %d after %d steps\n", preset, ((short *)TrialMission)[3],
               TrialMission[4] & 7, humans, props, size, result, steps);
        CHECK(steps > 5 && Humans == 0 && WalkMenu);
        SetupTrialMission(character, -1);
        free(file.data);
    }
    printf("missions: at most %d bytes, %d objects and %d primitives\n", largest, most_objects, most_packets);
}

/* Everybody in each theme finds textures: how many polygons have none. The models of the game do not, though they are called the same */
static int Bare(const char *path) {
    MotionFile file = Load(path);
    const u_char *data = (u_char *)file.data;
    int bare = 0;
    for (int i = 0; i < *(short *)(data + 4); i++) {
        const u_char *object = data + 8 + *(int *)(data + 8 + 16 * i + 12) + 12, *p = object + ((int *)object)[4];
        for (int n = ((int *)object)[5]; n > 0; n--, p += 4 + 4 * p[1]) {
            const unsigned short *uv = (const unsigned short *)(p + 4);
            if (!(p[3] & 4) || p[3] == 0x30) continue;
            int page = uv[3], corners = p[3] & 8 ? 4 : 3, u = 0, v = 0, there;
            for (int c = 0; c < corners; c++) u += uv[2 * c] & 255, v += uv[2 * c] >> 8;
            there = written[uv[1] >> 6 & 511][(uv[1] & 63) * 16] && written[(page >> 4 & 1) * 256 + v / corners][(page & 15) * 64 + (u / corners >> 2 - (page >> 7 & 3))];
            bare += !there;
        }
    }
    free(file.data);
    return bare;
}
/* The models that the game asks for, from Setup() on */
static char asked[64][32];
static int asks;
static const WalkModel *OpenIt(const char *name) {
    int i;
    for (i = 0; i < asks && strcmp(asked[i], name); i++);
    if (i == asks && asks < 64) strcpy(asked[asks++], name);
    return Open(name);
}
static int OnlyItsPeople(void) {
    int bare = 0, people = 0;
    for (int preset = 0; preset < 16; preset++) {
        char name[32];
        sprintf(name, "menu/preset%d.msn", preset);
        MotionFile file = Load(name);
        memcpy(TrialMission, file.data, MISSION);
        free(file.data);
        memset(written, 0, sizeof(written));
        asks = 0;
        SetupTrialMission(character, 1);
        for (int i = 0; i < asks; i++) {
            if (!strstr(asked[i], "human/") && !strstr(asked[i], "weapon/")) continue;
            if (strstr(asked[i], "SABRE")) continue; /* some of its faces have no texture on the disc itself */
            int none = strcmp(asked[i] + 6, character ? "human/AYAME.mad" : "human/RIKIMARU.mad") ? Bare(asked[i]) : 0; /* the textures of the player are not in a pack of these */
            if (none) printf("textures: %s, in mission %d, has %d polygons with none\n", asked[i], preset, none);
            bare += none;
            people++;
        }
        SetupTrialMission(character, -1);
    }
    printf("textures: %d models of people and weapons\n", people);
    CHECK(people > 100);
    return bare;
}

/* As the editor does it, one mission after another, however the one before ended: each one is played, and nothing is left of the others */
extern unsigned __sanitizer_get_current_allocated_bytes(void);
static void Repeated(void) {
    enum { GIVE_UP, DIE, WIN, WAYS, ROUNDS = 4 };
    unsigned used[ROUNDS];
    CHECK(OnlyItsPeople() == 0);
    for (int round = 0; round < ROUNDS; round++) {
        for (int n = 0; n < 2 * WAYS * WAYS; n++) {
            int way = n % 2 ? n / 2 % WAYS : n / 2 / WAYS, result; /* each one after each one */
            char name[24];
            sprintf(name, "menu/preset%d.msn", n * 5 % 16);
            MotionFile file = Load(name);
            memcpy(TrialMission, file.data, MISSION);
            free(file.data);
            SetupTrialMission(character, 1);
            CHECK(Humans > 1 && LIFE(0) > 0);
            steps = 0, leaves = way == GIVE_UP, wins_it = way == WIN, dies = way != GIVE_UP, last_step = way == WIN ? 400 : 60;
            result = RunTrialMission(character);
            if (steps <= 40) printf("again: %s, after another one, ends with %d in the step %d\n", name, result, steps);
            CHECK(steps > 40 && Humans == 0 && WalkMenu && !(SystemFlag & 4));
            CHECK(way == GIVE_UP ? result == 0 : way == DIE ? result == -1 : result != 0);
            SetupTrialMission(character, -1);
        }
        used[round] = __sanitizer_get_current_allocated_bytes();
        printf("again: %d missions, %d bytes in use\n", 2 * WAYS * WAYS, (int)used[round]);
    }
    /* the first round leaves the models in the memory, which stay */
    CHECK(used[ROUNDS - 1] == used[1]);
}

/* Those that anybody can bring: that no byte of them breaks anything */
static void Corrupted(void) {
    static u_char good[MISSION], bytes[2 * MISSION], back[MISSION];
    int accepted = 0, played_ones = 0;
    MotionFile file = Load("menu/preset3.msn");
    memcpy(good, file.data, MISSION);
    int size = TrialPack(good, MISSION, bytes);
    for (int n = 0; n < 20000; n++) {
        u_char *exact = malloc(size), *out = malloc(MISSION);
        int length = n % 5 ? size : rand() % size;
        memcpy(exact, bytes, size);
        for (int i = rand() % 4; i >= 0; i--) exact[rand() % size] = rand();
        u_char *cut = malloc(length);
        memcpy(cut, exact, length);
        if (TrialUnpack(cut, length, out, MISSION) == 0) TrialCheck(out);
        free(cut), free(exact), free(out);
    }
    for (int n = 0; n < 4000; n++) {
        memcpy(back, good, MISSION);
        for (int i = rand() % 3; i >= 0; i--) back[n % 2 ? rand() % 100 : rand() % MISSION] = rand();
        if (TrialCheck(back) < 0) continue;
        accepted++;
        if (n % 160 > 5) continue;
        memcpy(TrialMission, back, MISSION);
        SetupTrialMission(character, 1);
        steps = 0, dies = 1, last_step = 60;
        RunTrialMission(character);
        SetupTrialMission(character, -1);
        played_ones++;
    }
    printf("corrupted: of 4000, %d accepted and %d of them played\n", accepted, played_ones);
    CHECK(accepted > 100 && played_ones > 5);
}

/* What is written on the screen, once each time that it is another thing */
extern void __real_TrialDrawTelop(void *org, int x, int y, u_char *text);
static char told[32][100];
static int says; /* prints it */
void __wrap_TrialDrawTelop(void *org, int x, int y, u_char *text) {
    static int next;
    int i;
    for (i = 0; i < 32 && strcmp(told[i], (char *)text); i++);
    if (i == 32) {
        CHECK(strlen((char *)text) < 100);
        strcpy(told[next++ % 32], (char *)text);
        if (says || getenv("SAYS")) printf("  %d, %d: %s\n", frames, (int)(script - scripted), (char *)text);
    }
    __real_TrialDrawTelop(org, x, y, text);
}

/* Makes a mission from nothing, plays it, saves it, and then finds it in the VMU, changes it and saves it as another one */
static void Making(void) {
    enum { W = WAITS, A = CIRCLE, B = CROSS, L = 4, R = 8 };
    static const unsigned keys[] = {W, DOWN, A, W, W, /* create */
        A, W, W, A, RIGHT, A, DOWN, A, W, START, W, W, /* its name, with a keyboard too */
        DOWN, A, W, W, A, A, START, W, W, /* who */
        DOWN, DOWN, RIGHT, DOWN, RIGHT, START, W, W, W, W, /* another theme, to kill somebody */
        W, A, RIGHT, A, R, R, A, DOWN, A, TRIANGLE | LEFT, W, B, /* squares, seen in 3D, and one less */
        START, A, W, W, UP, UP, R, A, RIGHT, R, A, /* who there is */
        START, A, W, W, A, UP, A, UP, A, A, START, W, /* where they go */
        START, DOWN, DOWN, A, W, W, W, W, W, W, W, W, /* tries it */
        START, DOWN, DOWN, DOWN, DOWN, A, W, W, A, W, W, A, W, W, A, W, W, /* saves it and leaves */
        DOWN, DOWN, A, W, W, W, W, W, W, A, W, W, W, W, /* finds it */
        A, RIGHT, A, START, DOWN, DOWN, DOWN, DOWN, A, W, W, A, W, W, A, W, W, A, W, W, W, /* changes it, and saves it apart */
        A, W, W, W, W, A, W, W, A, W, W, A, W, W, W, W, W, W, W, A, W, W, A, W, W, B, W, W, B, W, W, B, W, W, B, W, W, W, W, B, W, W, W, /* plays one of the disc */
        DOWN, DOWN, DOWN, A, W, W, W, W, W, W, 0};
    script = scripted = keys, again = keys + rand() % 90;
    __real_RunMissionEditor();
}

/* The same buttons, which take it elsewhere, and then some by chance, with two missions in the VMU and three files that are not */
/* One of the disc, or with UP the last one of the VMU, up to its results: a new record, with a name, and it is saved */
static void Winning(void) {
    enum { W = WAITS, A = CIRCLE };
    static const unsigned keys[] = {W, A, W, W, A, W, W, A, W, W, W, A, W, W, W, W, W, W, W, W, W, W, W, W, W, W,
        A, W, W, A, DOWN, A, START, W, W, W, A, W, W, W, A, W, W, W, A, W, W, W, A, W, W,
        W, UP, A, W, W, A, W, W, W, A, W, W, W, W, W, W, W, W, W, W, W, W, W, W,
        A, W, W, A, DOWN, A, START, W, W, W, A, W, W, W, A, W, W, W, A, W, W, W, A, W, W, CROSS, W, W, CROSS, W, W, CROSS, W, 0};
    script = scripted = again = keys;
    __real_RunMissionEditor();
}

static int again_and_again;
static void Unlucky(void) {
    if (again_and_again) { vmu_state == '3' ? Winning() : Making(); return; }
    vmu_there = vmu_state != '0', vmu_full = vmu_state == '1', most_frames = 15000;
    for (vmu_files = 0; vmu_files < 5; vmu_files++) {
        char name[24];
        sprintf(name, "menu/preset%d.msn", vmu_files);
        MotionFile file = Load(name);
        sprintf(vmu[vmu_files].name, "TM%07x", vmu_files * 77);
        vmu[vmu_files].size = TrialPack((u_char *)file.data, MISSION, vmu[vmu_files].bytes);
        if (vmu_files % 2 == 0) vmu[vmu_files].size /= 1 + vmu_files, vmu[vmu_files].bytes[rand() % vmu[vmu_files].size] ^= 255;
        free(file.data);
    }
    int entered = 0;
    again_and_again = 1;
    if (!__builtin_setjmp(stop)) while (1) entered++, RunTrial();
    printf("unlucky: in %d times, won by force %d times\n", entered, wins);
    printf("unlucky: %d files in the VMU, listed %d times, read %d, written %d, deleted %d\n", vmu_files, tried[WALK_CARD_LIST], tried[WALK_CARD_READ], tried[WALK_CARD_WRITE], tried[WALK_CARD_DELETE]);
    CHECK(vmu_state >= '2' || vmu_files <= 5);
}

/* The title that nobody has written, in the keyboard: it stays whole, and with letters that can be seen unless the language is Japanese */
static void Titled(void) {
    extern unsigned char TrialTextEntry[32];
    extern void TrialShowTextEntry(short mode);
    static const unsigned keys[] = {WAITS, START, WAITS, WAITS, 0};
    static const char given[] = "\214\325\202\314\212\252\224C\226\261\201@\223\271\217\352"; /* 虎の巻任務　道場 */
    char seen[17] = "";
    strcpy((char *)TrialTextEntry, given);
    script = scripted = again = keys;
    TrialShowTextEntry(0);
    if (WalkLanguage == WALK_JAPANESE) CHECK(!strcmp((char *)TrialTextEntry, given));
    else for (int i = 0; i < 15 && TrialTextEntry[2 * i]; i++) {
        int code = TrialTextEntry[2 * i] << 8 | TrialTextEntry[2 * i + 1];
        CHECK(code == 0x8140 || code >= 0x8260 && code <= 0x8279);
        seen[i] = code == 0x8140 ? ' ' : code - 0x8260 + 'A';
    }
    printf("titled: language %d, '%s'\n", WalkLanguage, seen);
    CHECK(WalkLanguage == WALK_JAPANESE || strstr(seen, "MISS") || strstr(seen, "MISION"));
    memset(TrialTextEntry, 0, sizeof(TrialTextEntry));
}

static int edits;
void __wrap_RunMissionEditor(void) {
    edits++;
    if (part == 'm' || part == 'n') Missions();
    else if (part == 'c') Corrupted();
    else if (part == 'r') Repeated();
    else if (part == 'e') {
        Titled();
        Making();
        printf("made: %d in the VMU, '%s', of %d bytes\n", vmu_files, vmu[0].title, vmu[0].size);
        CHECK(vmu_files >= 1 && !strcmp(vmu[0].title, "AABz9"));
    } else if (part == 'v') Unlucky();
    else if (!__builtin_setjmp(stop)) __real_RunMissionEditor();
}

int main(int argc, char **argv) {
    setvbuf(stdout, 0, 2, 0);
    CHECK(argc >= 4);
    folder = argv[1], who = argv[2], part = argv[3][0], vmu_state = argv[3][1];
    if (argc > 4) WalkLanguage = argv[4][0] - '0';
    character = who[0] == 'A';
    corrupting = 1; /* glyphs of any kind */
    WalkSystem system = {OpenIt, Read, TrialFrame, Play, Glyph, ScreenPad, Playing, Movie, Process, TrialCard, PlayPad, ShowThat, Key};
    WalkSetup(&system);
    MenuState();
    Enter(1);
    CHECK(WalkTables(&tables) == 0);
    srand(1);
    if (part == 't') { /* EDITOR, its last option, that is to leave, and a game is started */
        enum { W = WAITS };
        static const unsigned keys[] = {W, CIRCLE, W, DOWN, DOWN, CIRCLE, W, W, W, DOWN, DOWN, DOWN, CIRCLE, W, W, W, 0};
        script = keys, answer = CIRCLE;
        int who = MenuTitle();
        printf("title: in the editor %d times, then character %d\n", edits, who);
        CHECK(!*script && edits == 1 && (who == 0 || who == 1) && !WalkTrial && WalkMenu);
        return 0;
    }
    RunTrial();
    if (part != 's' && part != 'e' && part != 'v') CHECK(!WalkTrial && WalkMenu && Humans == 0);
    if (part == 'e') CHECK(no_player > 0);
    CHECK(!erased || written[256][968] && written[511][976]); /* the buttons of the question of the editor are there again */
    printf("trial %c: done, %d frames, %d stages, %d frames of the preview\n", part, frames, stages, no_player);
    return 0;
}
