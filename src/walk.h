#ifndef WALK_H
#define WALK_H

#include "motion.h"

/* The characters on the map of a stage, run by the game's own code, unmodified: APPEAR.C and
 * WORLD.C (who there is and where), HUMAN.C and CONFLICT.C (floors, walls and hits), MOTION.C
 * (what they do), THINK.C, CAMERA.C, ITEM.C, EFFECT.C (smoke, blood, shadows...) and INFOVIEW.C
 * (what is written over the picture), SEMNG.C and AUDIO.C (sounds), STAGE.C and CHRANIM.C (what
 * happens in the stage, and its scenes). The screens around it are in menu.c. */

typedef struct {
    int pieces;
    const int *parent;        /* of each piece, an earlier one or -1 */
    const short (*offset)[3]; /* and where it joins it */
    const void *model;        /* for whoever draws it */
} WalkModel;

typedef struct {
    const WalkModel *model;
    const int *place; /* x, y, z, looked at in each frame */
    int turn;
} WalkProp;

/* The missions of the editor in the VMU */
#define WALK_CARD_FILES 15 /* those that the game can list */
typedef struct {
    int count;
    char names[WALK_CARD_FILES][13];
} WalkCardList;
typedef struct {
    char name[13], title[33]; /* the last one, for who looks at the files of the VMU */
    int size; /* when it is read, how much room there is, and then how much there was */
    unsigned char *bytes;
} WalkCardFile;

typedef struct {
    MotionFile area;   /* STAGE.ACM; changed, and in use from then on, as the next one */
    MotionFile boss;   /* BALMER.ACM, only in WALK_SHIP: the area where the captain walks */
    MotionFile tables; /* the data of MAIN.EXE, from tools/extract.py */
    MotionFile layout; /* IE_1 to IE_3: the enemies and the items on the floor; in use too */
    MotionFile images; /* a texture pack, for where they are in the VRAM */
    int character;     /* 0: Rikimaru, 1: Ayame */
    MotionFile events; /* STAGE<n>.ESD: what happens and when; in use from then on, as the next one */
    MotionFile scenes; /* STAGE<n>R.CAD or STAGE<n>A.CAD, in memory of malloc(), which it keeps */
    MotionFile construction; /* STAGE.CON: its doors and other effects; in use from then on */
    MotionFile scrolls;      /* a texture pack, already in the VRAM: those that move, in the order of it */
    MotionFile chart;        /* and another one: the map that select shows */
} WalkFiles;

/* What the game asks of main.c */
typedef struct {
    const WalkModel *(*open)(const char *name); /* such as "human/ROUNIN.mad"; never fails */
    MotionFile (*read)(const char *name); /* such as "menu/title.arc", in memory of malloc(); never fails */
    void (*frame)(void); /* for each frame of a scene, a screen or the pause: shows it and waits */
    void (*play)(int id, int repeats); /* a voice, or music from 100 on; stops them if -1 */
    /* A letter of the subtitles, as 16-bit texels of the PS1, WALK_GLYPH by WALK_GLYPH of them: in Latin-1, or in
     * Shift-JIS, from 0x8000 on. Returns how many of the ones across it takes */
    int (*glyph)(unsigned code, unsigned short *pixels);
    unsigned (*pad)(void);     /* that of the screens and the pause, as PadRead() */
    int (*playing)(void);      /* how much of the last voice has been heard, of 1000, or -1 if it is over */
    void (*movie)(int which);  /* one of WALK_OPENING..., until it ends or something is pressed */
    void (*process)(int next); /* the game goes on to another of its programs; never returns */
    /* The VMU: starts to save or load that, which has to stay there until WALK_CARD_WAIT, to ask for each frame, is not WALK_CARD_BUSY */
    int (*card)(int operation, void *data, int size);
    unsigned (*play_pad)(void); /* that of the game, for WalkStep(), when it is not main.c that calls it */
    /* The stage is that map, as MAP.MAD, in memory of malloc() that it keeps, with those models; with 0 there is none, nor its textures */
    void (*stage)(const MotionFile *map, const WalkProp *props, int count);
    /* The next thing typed in a keyboard, in ASCII or one of WALK_KEY_LEFT..., or 0. Until the next pad() the keys are not buttons */
    int (*key)(void);
} WalkSystem;
enum { WALK_KEY_LEFT = 1, WALK_KEY_RIGHT };
/* PRESENT gives at once a bit for each VMU. LIST is for a WalkCardList, and the others for a WalkCardFile, looked for in all of the VMUs */
enum { WALK_CARD_SAVE, WALK_CARD_LOAD, WALK_CARD_WAIT, WALK_CARD_PRESENT, WALK_CARD_LIST, WALK_CARD_READ, WALK_CARD_WRITE, WALK_CARD_DELETE };
enum { WALK_CARD_DONE, WALK_CARD_BUSY, WALK_CARD_NONE = -4 /* no VMU */, WALK_CARD_EMPTY /* nothing of this game */, WALK_CARD_FULL, WALK_CARD_WRONG };
enum { WALK_LOGO, WALK_OPENING, WALK_TRAINING, WALK_END_RIKIMARU, WALK_END_AYAME, WALK_CREDITS };
void WalkSetup(const WalkSystem *system); /* before anything else */
/* The next one, with the data of MAIN.EXE: the screens use it too, so before MenuTitle(). Returns 0, or -1 */
int WalkTables(const MotionFile *tables); /* with 0, the last ones again */

/* After MotionLoad(). Returns 0, or -1 when a file is malformed. It can be done again, with files that
 * have not been used, and the last ones can be freed after that. */
int WalkInit(const WalkFiles *files);
/* With the PsyZ sound started: the sounds of the stage and its characters, a .VAB
 * file in memory of malloc(), which it keeps. Returns 0, or -1 when it is malformed. */
int WalkSound(const MotionFile *bank);
void WalkRestart(void); /* from the start of the stage, with the items that were chosen */
void WalkSkipScene(void); /* from WalkSystem.frame: the scene, if there is one, goes on to its end */

/* One frame of the game. `pad`: that of the PS1, as PadRead() gives it; main.c has the table of what
 * is what on the Dreamcast. Start pauses, and select shows the map while it is held. These two are not of the PS1: */
/* While it is held, the camera, and only it, faces the nearest enemy that was seen when it was pressed, if there is one, unless
 * the enemy dies, goes away or hides. If there was none it is PADL1, to look around, until it is let go of. Meanwhile the cross,
 * when it is pressed with a direction, is a dash that way instead of a jump, one for each press. With the stick at rest it is a
 * dash backwards, without turning round, and with the stick down a jump backwards.
 * The player goes to any side facing that one, and stepping back parries, as in the PS1 */
#define WALK_LOCK (1 << 16)
#define WALK_GUARD (1 << 17) /* while it is held the player parries what comes from ahead, whatever the stick does, in any difficulty */
#define WALK_CENTER (1 << 18) /* when it is pressed the camera goes behind the player, or behind the line to who is locked */
void WalkStep(unsigned pad);
/* For the screen of the VMU, 48 x 32, a bit per point: what is around the player, who is always in the middle. To be called for each frame,
 * as it only looks at a part of it each time; with 0 it draws nothing */
#define WALK_LCD_BYTES (48 / 8 * 32)
void WalkRadar(unsigned char *lcd);

/* The analog stick, -128 to 127 with down and right positive. Returns the bits of the D-pad, for WalkStep(), and
 * keeps where it is for the next steps: the player goes there, from the camera, with somebody locked or not, in proportion
 * to how far it is. With 0, 0 the bits of the D-pad do as in the PS1: they turn, and up and down go. */
#ifndef WALK_DEAD_ZONE
#define WALK_DEAD_ZONE 30 /* it rests nearer than this */
#endif
#define WALK_STICK_FULL 110 /* and from here on it is all the way */
unsigned WalkStick(int x, int y);
/* As in the PS1: the stick is only the D-pad, which turns, goes ahead and steps back. But with somebody locked it goes around that one too */
extern int WalkTank;
/* Where the camera is: as in the PS1; or always behind the player, as soon as it goes somewhere else */
enum { WALK_CAMERA_NORMAL, WALK_CAMERA_FOLLOW, WALK_CAMERAS };
extern int WalkCameraMode;
extern int WalkInvertCamera; /* looking around, or aiming, up is down: what the options call NORMAL */

extern int WalkInvincible; /* not at the start, and nothing but main.c changes it: hits push the player but take no life; a bottomless fall still kills */

/* The player */
const int *WalkPosition(void); /* x, y, z of the feet, or 0 if there is no player, as in the preview of the editor */
int WalkAngle(void);
int WalkMotion(void); /* id, such as 0x600 for running */
int WalkLife(void);
int WalkRumble(void); /* after each step, how much the pad has to shake: 0 to 255 */
int WalkLocked(void); /* number of the enemy in HumanGroup that WALK_LOCK holds, or -1 */

const void *WalkCamera(int eye[3]); /* MATRIX that turns the world to how it is seen */

/* The characters to draw: chooses the one that the next functions are about, or returns 0 when
 * there are no more. `hidden` has a bit per piece that is not drawn: legs and waist, in water */
const WalkModel *WalkCharacter(int number, unsigned *hidden);
/* If it swims or gets out of the water: nothing of it is seen below that height, that of the water or then that of the bank, as
 * neither of them hides it: they are drawn before */
int WalkWater(int *level);
const void *WalkMatrix(int piece); /* MATRIX relative to its parent; of all of it if -1 */
/* What it holds: 0 and 1, or 0 when there is nothing there. `piece`: the one it goes with */
const WalkModel *WalkWeapon(int number, int *piece, const void **matrix);

/* What else to draw since the last step: objects, with the MATRIX from them to the camera, until
 * it returns 0, and primitives of the GPU */
#define WALK_MAX_OBJECTS 128
#define WALK_MAX_PACKETS 1000 /* a mission has some 200, and the editor all of the squares that it shows */
typedef struct {
    int depth; /* a quarter of the distance, so up to 5000 */
    int length;
    int blend; /* mode to set before it, or -1 */
    unsigned words[12];
} WalkPacket;
const WalkModel *WalkObject(int number, const void **matrix, unsigned *hidden); /* as in WalkCharacter() */
const WalkPacket *WalkPackets(int *count);

/* menu.c: the screens of the game, by its own code. They use the VRAM of the stage, so its textures have
 * to be sent again after them */
extern int WalkMenu; /* there is a screen instead of the stage, until WalkRestart() */
extern int WalkWide; /* and how many points across it is, or 0 if it is of 320 */
extern int StageID; /* the stage, from 0 as in the game, where the fourth mission is 9: all but the first have files of their own in stage2/, stage3/, stage10/, stage11/, stage4/, stage5/, stage6/, stage7/ and stage8/ */
enum { WALK_SHIP = 4 }; /* the seventh mission */
enum { MENU_TO_TITLE, MENU_TO_REPLAY, MENU_TO_STAGE };
int MenuNext(int process); /* where what WalkSystem.process got goes: the title, the same stage again or another one, now in StageID */
extern int WalkLayout;  /* of the enemies, as it was chosen: 1 to 3, or 0 for any */
void MenuRecover(void); /* what is in the VMU, if there is something, before MenuTitle() */
int MenuTitle(void);    /* the title and the choice of character, which it returns, mission and layout */
int MenuChosen(void);   /* the choice of character is over, in its last frame */
void MenuLoading(void); /* leaves on the screen what the mission is */
void MenuItems(int layout); /* after WalkInit(): the choice of items */
extern int WalkBriefing; /* what is said before the mission is being shown */
void MenuBriefing(int heard); /* before each of its frames: the text of what is heard, see WalkSystem.playing */
/* In place of the primitives of the last frame, the subtitle of that frame of a movie. `lines`: see training() of tools/languages.py */
void MenuCaption(const MotionFile *lines, int frame);
void MenuLegend(void);  /* what the buttons do, over the pause: before what goes over it */
int MenuVolume(int voice); /* 0 to 127: that of the voices, or that of the music */
int MenuMono(void);
void MenuState(void);   /* what the game remembers between its programs, the first time */

/* trial.c: the mission editor, from its menu until it is left */
void RunTrial(void);
extern int WalkTrial;   /* it is there */
extern int WalkPlaying; /* and WalkSystem.frame is for one of a mission, not of a screen */

/* draw.c, for walk.c and menu.c */
void DrawPiece(const void *model, int hidden);
void DrawStart(void);
#define WALK_GLYPH 24 /* texels high */

/* It is chosen in the title. The files of its folder of the disc go before the others */
enum { WALK_SPANISH, WALK_ENGLISH, WALK_JAPANESE, WALK_FRENCH, WALK_ITALIAN, WALK_PORTUGUESE, WALK_LANGUAGES };
extern int WalkLanguage;
/* And, apart from it, that of the voices, whose files are in another folder; the scenes have one with each */
enum { WALK_VOICES_ENGLISH, WALK_VOICES_JAPANESE, WALK_VOICES_FRENCH, WALK_VOICES_ITALIAN, WALK_VOICES };
extern int WalkVoices;
extern int (*DrawGlyph)(unsigned code, unsigned short *pixels);
int DrawImages(const MotionFile *file);
int DrawScroll(const MotionFile *file, int number, int x, int y);
int DrawChart(const MotionFile *file);

#endif
