/* What the screens of the game need: the title and the choice of character of MENU.EXE (TITLE.C, TITLEMESH.C,
 * CHARACTER.C and FRONTEND.C), and those of MAIN.EXE for the items, the results and losing. On the PS1
 * these are programs that leave tenchu_state to one another; here WalkSystem.process goes on to the next. */
#define MENU_DEFINE_PERSISTENT_RESET
#include "../menu.exe/persistent.h"
#include "../menu.exe/title.h"
#include "../menu.exe/character.h"
#include "../menu.exe/mission.h"
#include "../menu.exe/options.h"
#include "effect.h"
#include "font.h"
#include "gameflow.h"
#include "images.h"
#include "music.h"
#include "padcmd.h"
#include "sound.h"

#include "walk.h"

extern int sprintf(char *out, const char *format, ...);
extern void *memchr(const void *where, int what, __SIZE_TYPE__ size), free(void *memory);
#define COUNT(array) (sizeof(array) / sizeof((array)[0]))

int WalkMenu, WalkWide, WalkCameraMode, WalkLanguage, WalkVoices = WALK_VOICES_JAPANESE, WalkLayout, WalkBriefing;
enum { MENU_TRAINING = 1, MENU_EDITOR, MENU_OPTIONS }; /* of the title */
extern u8 STAGE_LAYOUT_NUMBER;

/* Globals of MENU.EXE */
ArcFile *TitleImageArchive, *CharacterImageArchive;
short TitleMeshX[TITLE_MESH_VERTICES][TITLE_MESH_VERTICES], TitleMeshY[TITLE_MESH_VERTICES][TITLE_MESH_VERTICES];
short TitleMeshPhase[TITLE_MESH_VERTICES][TITLE_MESH_VERTICES];
POLY_FT4 TitleMeshPolygons[TITLE_MESH_CELLS * TITLE_MESH_CELLS];
GsSPRITE TitleSealSprites[TITLE_SEAL_COUNT], TitleLogoSprite, TitleGenreSprite, TitleSubtitleSprite;
GsSPRITE TitleRomanLogoSprite, TitleKunaiSprite, TitleTrademarkSprite, TitleSparkSprite, TitleCopyrightSprites[2];
GsSPRITE TitleImpactSprite, TitleBloodSprite, TitleMenuSprites[TITLE_MENU_ITEMS][2];
TitlePalette TitleSealPalette, TitleBloodPalette;
short TitleSealClutX, TitleSealClutY, TitleBloodClutX, TitleBloodClutY, TitleBloodFrame;
int TitleSealFrame, TitleSealAngle, TitleSealSpeed, TitleLogoFrame, TitleGenreFrame, TitleSubtitleFrame;
int TitleKunaiFrame, TitleCopyrightFrame, TitleSelection, TitlePadRetryFrames;
u_long *CharacterModelData[N_PLAYABLE_CHARACTERS], *CharacterMotionData, *CharacterWeaponData[N_PLAYABLE_CHARACTERS];
ModelArchiveType *CharacterModels[N_PLAYABLE_CHARACTERS];
MotionManager *CharacterMotions[N_PLAYABLE_CHARACTERS];
BackGround *CharacterBackground;
OrnamentType *CharacterWeapons[CHARACTER_SELECTION_WEAPONS];
Sprite3D *CharacterSprites[CHARACTER_SELECTION_SPRITES], *MenuFadeSprite;
short MenuWideMode;
void (*MenuDrawCallback)(int);

/* Those of MISSION.C */
u_long *MissionImageArchive;
Sprite3D *MissionPreview, *MissionTitles[2], *MissionCursor, *MissionOverallRank;
MenuImageGrid *MissionBackground, *MissionBanner;
u8 MissionUnlocked;
short MissionSelection, MissionLayoutSelection, MissionInputReady;
int MissionButtons, MissionPressedButtons;
Sprite3D *MissionRankSprites[N_STAGE_RANKS][N_STAGE_LAYOUTS], *MissionUnplayedSprites[N_STAGE_LAYOUTS];
GsSPRITE *MissionVisibleRanks[N_STAGE_LAYOUTS];
short MissionLayoutRanks[MISSION_COUNT][N_STAGE_LAYOUTS], MissionBestRanks[MISSION_COUNT];
short MissionBannerX, MissionBannerY, MissionFirstBannerColumn, MissionFirstRank, MissionFirstTitle, MissionRevealFlag;

/* And of OPTIONS.C */
ArcFile *OptionsImageArchive;
BackGround *OptionsBackground;
Sprite3D *OptionsHeaders[2], *OptionsHelp[2], *OptionsSmallPanel, *OptionsCheckmark, *OptionDigitSprites[10], *OptionsCursor;
Sprite3D *OptionSwords[10], *OptionLabels[10], *ControlOptionPanels[2], *ControlSchemeLabels[4], *ControlActionLabels[6];
int OptionsButtons, OptionsPreviousButtons, OptionsMusicTrack = MUSIC_TRACK_CHARA;
short OptionsNextScreen, OptionsSelection, OptionsListSlide, ControlOptionSlide, ControlOptionScheme;
short VolumeOptionSlide, VolumeOptionSelection, VolumePositions[2], VolumeSavedLevels[2];
Sprite3D *VolumeSliders[2], *VolumeLabels[2], *VolumePanel, *SoundTestLabels[2], *SoundTestPanel;
short SoundTestSlide, SoundTestSelection, SoundTestChoices[2], SoundTestEffects[100];
Sprite3D *ChoiceOptionHeader, *ChoiceOptionLabels[7];
short ChoiceOptionSlide, ChoiceOptionScreen, ChoiceOptionFirst, ChoiceOptionCount, ChoiceOptionSelection, ChoiceCardOperation, ChoicePreviousLanguage;
short RecordCharacter, RecordExiting, RecordRanks[N_PLAYABLE_CHARACTERS][RECORD_STAGE_COUNT][N_STAGE_LAYOUTS];
Sprite3D *RecordNameplates[N_PLAYABLE_CHARACTERS], *RecordRankSprites[N_STAGE_RANKS], *RecordStageLabels[RECORD_STAGE_COUNT], *RecordWidgets[4];
OptionRecord OptionRecords[N_PLAYABLE_CHARACTERS][RECORD_STAGE_COUNT];

/* Its data */
packed_stage_id MissionStageOrder[MISSION_COUNT + 1] = {STAGE_ID_TRAINING, STAGE_ID_EVIL_MERCHANT, STAGE_ID_SECRET_MESSAGE, STAGE_ID_CAPTIVE_NINJA,
    STAGE_ID_CHECKPOINT, STAGE_ID_CORRUPT_MINISTER, STAGE_ID_MANJI_CULT, STAGE_ID_PIRATES, STAGE_ID_CURE_PRINCESS, STAGE_ID_RECLAIM_CASTLE, STAGE_ID_FREE_PRINCESS};
packed_stage_id RecordStageOrder[RECORD_STAGE_COUNT] = {STAGE_ID_TRAINING, STAGE_ID_EVIL_MERCHANT, STAGE_ID_SECRET_MESSAGE, STAGE_ID_CAPTIVE_NINJA,
    STAGE_ID_CHECKPOINT, STAGE_ID_CORRUPT_MINISTER, STAGE_ID_MANJI_CULT, STAGE_ID_PIRATES, STAGE_ID_CURE_PRINCESS, STAGE_ID_RECLAIM_CASTLE, STAGE_ID_FREE_PRINCESS};
MissionCursorPosition MissionCursorTargets[MISSION_COUNT] = {{-10, -50}, {-65, -20}, {150, -20}, {150, -80}, {-105, -40}, {-200, -35}, {-140, -5}, {240, -65}, {-155, -70}, {-90, -105}};
MissionCursorPosition MissionCursorStarts[MISSION_COUNT] = {{30, -250}, {-25, -220}, {190, -220}, {190, -280}, {-65, -240}, {-160, -235}, {-100, -205}, {280, -265}, {-115, -270}, {-50, -305}};
extern char MissionEnglishArchive[], MissionJapaneseArchive[];
char *MissionImagePaths[N_LANGUAGES] = {[LANG_ENGLISH] = MissionEnglishArchive, [LANG_JAPANESE] = MissionJapaneseArchive};
int SoundTestMusic[19] = {14, 15, 0, 1, 2, 9, 10, 3, 4, 5, 6, 7, 8, 13, 16, 18, 17, 11, 12};
OptionLabelPosition ControlLabelPositions[8][N_LANGUAGES]; /* of the pad of the PS1, whose screen is not used */
short ControlLabelActions[4][8];
char RecordNumberFormat[4] = "%d", RecordSecondsFormat[8] = "%02d";
short TitleBloodColorOrder[TITLE_SEAL_COUNT] = {3, 6, 7, 5, 9, 2, 1, 4, 8};
MotionRegistType RikimaruSelectionMotions[9] = {{0, 29}, {0x108, 475}, {0x109, 476}, {0x10A, 477}, {0x102, 17},
    {CHARACTER_MOTION_WAITING, 505}, {CHARACTER_MOTION_CONFIRM, 506}, {CHARACTER_MOTION_SELECTED, 507}, {-1, -1}};
MotionRegistType AyameSelectionMotions[8] = {{0, 23}, {0x108, 478}, {0x109, 479}, {0x10A, 480},
    {CHARACTER_MOTION_WAITING, 501}, {CHARACTER_MOTION_CONFIRM, 502}, {CHARACTER_MOTION_SELECTED, 503}, {-1, -1}};
extern char CharacterEnglishArchive[], CharacterJapaneseArchive[];
static char results_of_training_english[] = "K:\\TRN_ENG.TIM", results_of_training_japanese[] = "K:\\TRN_JAP.TIM";
char *MISSION_SCORE_BACKGROUND_PATHS[N_LANGUAGES] = {[LANG_ENGLISH] = results_of_training_english, [LANG_JAPANESE] = results_of_training_japanese};
char *CharacterImagePaths[N_LANGUAGES] = {[LANG_ENGLISH] = CharacterEnglishArchive,
                                          [LANG_JAPANESE] = CharacterJapaneseArchive};

/* And from MAIN.EXE: the logical number, less 100, of each piece of music */
static const u8 track_ids[MUSIC_TRACK_COUNT] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 26, 27, 9, 10, 11, 12, 13, 14, 15, 30};

extern MotionFile ReadFile(const char *name); /* walk.c */
extern void PlaySong(int id, int repeats), NextProcess(int id), PlayMovie(int which);
extern int MenuCard(int operation, void *data, int size);

enum { NARRATION = 90 }; /* a voice, that of the stage and the language of the voices: see tools/extract.py */
void _PlayMusic(int track, int mode)
{
    /* the numbers from there on are those of INTRO.XA */
    PlaySong(track < MUSIC_TRACK_COUNT ? MUSIC_EVENT_ID_BASE + track_ids[track] : NARRATION, mode != 0);
}

/* CMakeLists.txt sends here the sounds of the screens: Sound() and SoundEx() need a character */
enum { SOUND_IDS = 2048 };
short MenuSound(Humanoid *from, short id) { return id < SOUND_IDS ? PlaySE(StageSE, id, SOUND_VOLUME_MAX) : -1; }
short MenuSoundEx(VECTOR *from, short id) { return PlaySE(StageSE, id, SOUND_VOLUME_MAX); }
/* And this, which frees the models and motions of the stage: here WalkInit() replaces them */
void MenuFreeStage(character_kind character, short stage) {}

int PadGetState(int port) { return PAD_STATE_STABLE; }
int PadSetMainMode(int port, int mode, int lock) { return 1; }

void exec_process_(int id)
{
    SsSetMVol(MASTER_VOLUME_MAX, MASTER_VOLUME_MAX); /* the pause silences it */
    WalkBriefing = CdaStatus.status = 0;
    CdaStop();
    NextProcess(id);
}

/* Only the map of the missions, of 640 points across, and some of the editor, of 512 */
void GsInitGraph2(unsigned short w, unsigned short h, unsigned short mode, unsigned short dither, unsigned short rgb24) { WalkWide = w > SCREEN_W ? w : 0; }
/* Of the movies in FRONTEND.C, for which there is no use: so that PsyZ does not bring its own drawing */
void GsInit3D(void) {}
void GsSwapDispBuff(void) {}


/* What is said before the mission, by briefing_screen_.c, which is compiled with this other name. Its text is only in Japanese: under
 * it goes that of the language, from briefing.txt, whose lines are shown in proportion to how much has been heard.
 * shortcut: that is about when each one is said, not exactly; to be right it needs the time of each line, for each voice */
extern void BriefingScreen(void);
static MotionFile said;

void MenuBriefing(int heard)
{
    static char line[2 * TELOP_VRAM_STRIP_WIDTH];
    static int shown;
    const char *text = said.data, *end = text + said.size;
    int from = 0;

    CdaStatus.status = heard >= 0 ? CdlStatRead : 0; /* until it is 0 the screen goes on */
    if (heard < 0)
    {
        shown = -1;
        return;
    }
    while (text < end)
    {
        const char *next = memchr(text, '\n', end - text);
        int size = (next != 0 ? next : end) - text;

        from += size + 1;
        if (next == 0 || heard * said.size < from * 1000)
        {
            if (size > 0 && size < sizeof(line))
            {
                if (shown != from)
                {
                    memcpy(line, text, size);
                    line[size] = 0;
                    SetupTelop((u8 *)line, 0);
                    shown = from;
                }
                draw_telop_line_(OTablePt->org, -(telop_text_width_((u8 *)line) / 2), 92, (u8 *)line);
            }
            return;
        }
        text = next + 1;
    }
}

void MenuCaption(const MotionFile *lines, int frame)
{
    static char line[2 * TELOP_VRAM_STRIP_WIDTH];
    static const char *shown;
    const char *text = lines->data, *end = text + lines->size, *next, *now = 0;
    int size = 0;

    while (text < end && (next = memchr(text, '\n', end - text)) != 0)
    {
        int from = 0;

        while (*text >= '0' && *text <= '9')
            from = from * 10 + *text++ - '0';
        if (from > frame || text == next)
            break;
        now = text + 1;
        size = next - now;
        text = next + 1;
    }
    DrawStart();
    if (size <= 0 || size >= sizeof(line))
    {
        shown = 0;
        return;
    }
    if (shown != now) /* before the first line there is none, so another movie never finds here that of the last one */
    {
        memcpy(line, now, size);
        line[size] = 0;
        SetupTelop((u8 *)line, 0);
        shown = now;
    }
    draw_telop_line_(OTablePt->org, -(telop_text_width_((u8 *)line) / 2), 92, (u8 *)line);
}

void briefing_screen_(void)
{
    free(said.data);
    said = ReadFile("briefing.txt");
    WalkBriefing = 1;
    BriefingScreen();
    WalkBriefing = CdaStatus.status = 0;
    PlaySong(-1, 0); /* it can be skipped */
}

void MenuState(void)
{
    if (MENU_STATE->magic != MENU_STATE_MAGIC)
    {
        InitMenuPersistentState();
        gfMemory = 1; /* and without a VMU nothing is kept */
        CHOSEN_STAGE = StageID;
    }
    /* The others are English with other files */
    CHOSEN_LANGUAGE = WalkLanguage == WALK_JAPANESE ? LANG_JAPANESE : LANG_ENGLISH;
}

/* The globals and the data of RESULTS.C, of ENDING.EXE */
u_short EndingButtons, EndingPreviousButtons;
extern short RunEndingResults(void);
extern char ending_result_english[], ending_result_japanese[], ending_rank_english[], ending_rank_japanese[];
char *EndingResultBackgroundPaths[N_LANGUAGES] = {[LANG_ENGLISH] = ending_result_english, [LANG_JAPANESE] = ending_result_japanese};
char *EndingRankArchivePaths[N_LANGUAGES] = {[LANG_ENGLISH] = ending_rank_english, [LANG_JAPANESE] = ending_rank_japanese};
char *MISSION_SCORE_RANK_ARCHIVE_PATHS[N_LANGUAGES] = {[LANG_ENGLISH] = ending_rank_english, [LANG_JAPANESE] = ending_rank_japanese};
void initialise_font(void) {} /* nor is it kept in the VRAM */
void MenuNoSounds(character_kind character, short stage) {} /* those that there are already */

/* The stage took its place in the VRAM, so that it has to be made again */
static void NewFade(void)
{
    if (MenuFadeSprite != 0)
        vfree(MenuFadeSprite);
    MenuFadeSprite = 0;
}

/* As main() of ENDING.EXE, after the last mission: what happens then, who made the game, and the results. Returns the next program */
static int Ending(void)
{
    short again;

    WalkMenu = 1;
    NewFade();
    PlayMovie(CHOSEN_CHARACTER == AYAME_0 ? WALK_END_AYAME : WALK_END_RIKIMARU);
    PlayMovie(WALK_CREDITS);
    MENU_STATE->StageNoMAX[MENU_STATE->CharType] = STAGE_UID_FREE_PRINCESS;
    again = RunEndingResults();
    CdaStop();
    if (again)
        GameRetry |= GAME_RETRY_REPLAY;
    else
        STAGE_LAYOUT_NUMBER = STAGE_LAYOUT_RANDOM;
    return again ? PROCESS_MAIN : PROCESS_MENU;
}

/* The results go on to the next stage, or to the end */
int MenuNext(int process)
{
    if (process == PROCESS_ENDING)
        process = Ending();
    if (process != PROCESS_MAIN || CHOSEN_STAGE > STAGE_ID_CORRUPT_MINISTER)
        return MENU_TO_TITLE;
    if (CHOSEN_STAGE == StageID)
        return MENU_TO_REPLAY;
    StageID = CHOSEN_STAGE;
    return MENU_TO_STAGE;
}

/* SelectMenuCharacter() still reads the pad when it ends, and if it was cancelled that would be the choice of
 * a character before the first one. The PS1 lets it read that */
static int choosing;
int MenuChosen(void)
{
    /* Its letters are solid and only their light is added, but PsyZ does the same with all of a sprite */
    if (choosing && CharacterSprites[2] != 0)
        CharacterSprites[2]->sprite.attribute &= ~GS_ATTR_SEMITRANS_ENABLE;
    return choosing && MenuFadeSprite != 0 && MenuFadeSprite->sprite.r >= MENU_FADE_MAX;
}

/* What the options have that is not of the game, with the letters of the subtitles: how the player moves, the camera, the buttons and the
 * two languages */
enum { ROW_CONTROL, ROW_CAMERA, ROW_VERTICAL, ROW_HELP, ROW_LANGUAGE, ROW_VOICES };
enum { LEGENDS = 10, ROW_OPTIONS = 10 /* in the VRAM, as the picture behind the options has the place of the first ones */ };
enum { LETTERS = 24 /* in a row, or half of them in Japanese */, ROW_WIDE = 240 /* texels */ };

static void OptionText(int row, char *text)
{
    static const char *const names[WALK_LANGUAGES][6] = {
        {"CONTROLES: ", "C\xC1MARA: ", "C\xC1M. VERTICAL: ", "VER CONTROLES", "IDIOMA: ", "VOCES: "},
        {"CONTROLS: ", "CAMERA: ", "VERTICAL CAM.: ", "VIEW CONTROLS", "LANGUAGE: ", "VOICES: "},
        {"\x91\x80\x8D\xEC\x81" "F", "\x83J\x83\x81\x83\x89\x81" "F", "\x8F\xE3\x89\xBA\x8E\x8B\x93_\x81" "F", "\x91\x80\x8D\xEC\x90\xE0\x96\xBE", "\x8C\xBE\x8C\xEA\x81" "F", "\x89\xB9\x90\xBA\x81" "F"},
        {"CONTR\xD4LE: ", "CAM\xC9RA: ", "CAM. VERTICALE: ", "VOIR LES COMMANDES", "LANGUE: ", "VOIX: "},
        {"COMANDI: ", "TELECAMERA: ", "CAM. VERTICALE: ", "VEDI I COMANDI", "LINGUA: ", "VOCI: "},
        {"CONTROLES: ", "C\xC2MERA: ", "C\xC2M. VERTICAL: ", "VER CONTROLES", "IDIOMA: ", "VOZES: "}};
    static const char *const control[WALK_LANGUAGES][2] = {
        {"ANAL\xD3GICO", "TANQUE"},
        {"ANALOG", "TANK"},
        {"\x83" "A\x83i\x83\x8D\x83O", "\x83\x89\x83W\x83R\x83\x93"},
        {"ANALOGIQUE", "TANK"},
        {"ANALOGICO", "CARRO"},
        {"ANAL\xD3GICO", "TANQUE"}};
    static const char *const camera[WALK_LANGUAGES][WALK_CAMERAS] = {
        {"NORMAL", "SEGUIMIENTO"},
        {"NORMAL", "FOLLOW"},
        {"\x95W\x8F\x80", "\x92\xC7\x8F]"},
        {"NORMALE", "SUIVI"},
        {"NORMALE", "INSEGUE"},
        {"NORMAL", "SEGUIR"}};
    static const char *const vertical[WALK_LANGUAGES][2] = {
        {"INVERTIDA", "NORMAL"},
        {"INVERTED", "NORMAL"},
        {"\x94\xBD\x93]", "\x95W\x8F\x80"},
        {"INVERS\xC9" "E", "NORMALE"},
        {"INVERTITA", "NORMALE"},
        {"INVERTIDA", "NORMAL"}};
    static const char *const voices[WALK_LANGUAGES][WALK_VOICES] = {
        {"INGL\xC9S", "JAPON\xC9S", "FRANC\xC9S", "ITALIANO"},
        {"ENGLISH", "JAPANESE", "FRENCH", "ITALIAN"},
        {"\x89p\x8C\xEA", "\x93\xFA\x96{\x8C\xEA", "\x83t\x83\x89\x83\x93\x83X\x8C\xEA", "\x83" "C\x83^\x83\x8A\x83" "A\x8C\xEA"},
        {"ANGLAIS", "JAPONAIS", "FRAN\xC7" "AIS", "ITALIEN"},
        {"INGLESE", "GIAPPONESE", "FRANCESE", "ITALIANO"},
        {"INGL\xCAS", "JAPON\xCAS", "FRANC\xCAS", "ITALIANO"}};
    static const char *const own[WALK_LANGUAGES] = {"ESPA\xD1OL", "ENGLISH", "\x93\xFA\x96{\x8C\xEA", "FRAN\xC7" "AIS", "ITALIANO", "PORTUGU\xCAS"};

    strcpy(text, names[WalkLanguage][row]);
    strcat(text, row == ROW_CONTROL ? control[WalkLanguage][WalkTank] : row == ROW_CAMERA ? camera[WalkLanguage][WalkCameraMode]
                 : row == ROW_VERTICAL ? vertical[WalkLanguage][WalkInvertCamera]
                 : row == ROW_LANGUAGE ? own[WalkLanguage] : row == ROW_VOICES ? voices[WalkLanguage][WalkVoices] : "");
}

/* Two columns of texture pages at the right of the VRAM, 16 bits per texel, ten rows in each half, where the stages have nothing. What the
 * title had there it reads again */
enum { ROWS_IN_PAGE = 10 };
static u8 row_wide[2 * ROWS_IN_PAGE]; /* texels that each one has */
static void DrawRow(int row, const char *text)
{
    static unsigned short pixels[WALK_GLYPH * WALK_GLYPH], line[WALK_GLYPH * ROW_WIDE];
    int wide = WalkLanguage == WALK_JAPANESE, at = 0, i;
    const u8 *letter = (const u8 *)text;
    RECT to;

    memset(line, 0, sizeof(line));
    while (*letter != 0)
    {
        unsigned code = *letter++;
        int across;

        if (wide)
            code = code << 8 | *letter++;
        across = DrawGlyph(code, pixels);
        if (at + across > ROW_WIDE)
            break;
        for (i = 0; i < WALK_GLYPH * across; i++)
            line[i / across * ROW_WIDE + at + i % across] = pixels[i / across * WALK_GLYPH + i % across];
        at += across;
    }
    row_wide[row] = at;
    setRECT(&to, TELOP_VRAM_X, row / ROWS_IN_PAGE * 256 + row % ROWS_IN_PAGE * WALK_GLYPH, ROW_WIDE, WALK_GLYPH);
    LoadImage(&to, (u_long *)line);
    DrawSync(0);
}

/* x: its middle */
static void ShowRow(int row, int x, int y, int light)
{
    /* one to one, as each pixel of the PS1 is two of the screen; those of Japanese are too small then */
    int scale = WalkLanguage == WALK_JAPANESE ? FIXED_ONE * 2 / 3 : FIXED_ONE / 2;
    GsSPRITE sprite = {.x = x - ROW_WIDE / 2 * scale / FIXED_ONE, .y = y, .w = ROW_WIDE, .h = WALK_GLYPH,
                       .tpage = 2 << 7 | row / ROWS_IN_PAGE << 4 | TELOP_VRAM_X / 64, .v = row % ROWS_IN_PAGE * WALK_GLYPH,
                       .scalex = scale, .scaley = scale, .r = light, .g = light, .b = light};

    GsSortSprite(&sprite, OTablePt, 3);
}

/* In the middle of the screen */
static void ShowMiddle(int row, int y, int light)
{
    ShowRow(row, (ROW_WIDE - row_wide[row]) / (WalkLanguage == WALK_JAPANESE ? 3 : 4), y, light); /* half of the rest, scaled as there */
}

extern void TrialLegend(int row, const char *text, int x, int y);
/* What each button does, in two columns under the word of the pause, or all of them from the options */
static void DrawLegend(int first)
{
    static const char *const legend[WALK_LANGUAGES][LEGENDS] = {
        {"L: BLOQUEAR", "R: FIJAR / MIRAR", "R+ABAJO: BLOQUEAR", "X: ATACAR   A: SALTAR", "B: AGACHARSE", "Y: USAR OBJETO", "ARRIBA: CENTRAR VISTA", "ABAJO: MAPA", "IZQ./DER.: OBJETO", "Y+START: ABANDONAR"},
        {"L: GUARD", "R: LOCK ON / LOOK", "R+BACK: GUARD", "X: ATTACK   A: JUMP", "B: CROUCH", "Y: USE THE ITEM", "UP: CENTER CAMERA", "DOWN: MAP", "LEFT/RIGHT: ITEM", "Y+START: GIVE UP"},
        {"\x82k\x81" "F\x96h\x8C\xE4", "\x82q\x81" "F\x92\x8D\x96\xDA\x81^\x8C\xA9\x89\xF1\x82\xB7", "\x82q\x81{\x8C\xE3\x81" "F\x96h\x8C\xE4", "\x82w\x81" "F\x8DU\x8C\x82\x81@\x82`\x81" "F\x92\xB5\x82\xD4", "\x82" "a\x81" "F\x82\xB5\x82\xE1\x82\xAA\x82\xDE", "\x82x\x81" "F\x93\xB9\x8B\xEF\x82\xF0\x8Eg\x82\xA4", "\x8F\xE3\x81" "F\x8E\x8B\x93_\x82\xF0\x96\xDF\x82\xB7", "\x89\xBA\x81" "F\x92n\x90}", "\x8D\xB6\x89" "E\x81" "F\x93\xB9\x8B\xEF\x82\xF0\x91I\x82\xD4", "\x82x\x81{\x82r\x81" "F\x94" "C\x96\xB1\x95\xFA\x8A\xFC"},
        {"L: GARDE", "R: VISER / REGARDER", "R+BAS: GARDE", "X: ATTAQUE   A: SAUT", "B: S'ACCROUPIR", "Y: UTILISER OBJET", "HAUT: RECENTRER", "BAS: CARTE", "GAUCHE/DROITE: OBJET", "Y+START: ABANDONNER"},
        {"L: GUARDIA", "R: MIRA / GUARDARE", "R+GI\xD9: GUARDIA", "X: ATTACCO   A: SALTO", "B: ABBASSARSI", "Y: USARE OGGETTO", "SU: CENTRARE", "GI\xD9: MAPPA", "SIN./DES.: OGGETTO", "Y+START: RINUNCIARE"},
        {"L: BLOQUEAR", "R: TRAVAR / OLHAR", "R+BAIXO: BLOQUEAR", "X: ATACAR   A: PULAR", "B: AGACHAR", "Y: USAR ITEM", "CIMA: CENTRAR VISTA", "BAIXO: MAPA", "ESQ./DIR.: ITEM", "Y+START: ABANDONAR"}};
    int i;

    for (i = 0; i < LEGENDS; i++)
        if (WalkTrial)
            TrialLegend(i, legend[WalkLanguage][i], i < LEGENDS / 2 ? -76 : 76, 30 + 15 * (i % (LEGENDS / 2)));
        else
            DrawRow(first + i, legend[WalkLanguage][i]);
}

void MenuLegend(void)
{
    int i;

    DrawLegend(0);
    for (i = 0; i < LEGENDS && !WalkTrial; i++)
        ShowRow(i, i < LEGENDS / 2 ? -76 : 76, 30 + 15 * (i % (LEGENDS / 2)), 128);
}

/* As FindSETone() of the AUDIO.C of MENU.EXE; here it is that of MAIN.EXE. CheckSound() has seen that these tables are there */
static int HasSound(int id)
{
    const VagAtr *tones = (const VagAtr *)((u8 *)StageSE->VABhead + sizeof(VabHdr) + VAB_PROGRAM_ATTRIBUTE_COUNT * sizeof(ProgAtr));
    int i;

    for (i = SOUND_ID_TONE(id); i < StageSE->program * VAB_TONES_PER_PROGRAM; i += VAB_TONES_PER_PROGRAM)
        if (tones[i].prog == SOUND_ID_PROGRAM(id) && tones[i].mode == 4)
            return 1;
    return 0;
}

/* That of MENU.EXE: -1 if there is none. The options look for the first hundred, and here some banks have fewer */
short MenuTone(SoundEffect *bank, short id) { return id >= SOUND_IDS || HasSound(id) ? id : -1; }

static void ReloadOptions(void)
{
    SetupOptionsImages(0);
    SetupOptionsImages(1);
    ChoiceOptionHeader = OptionsHeaders[1];
    ChoiceOptionHeader->sprite.v = ChoiceOptionHeader->id + ChoiceOptionHeader->sprite.h * 2; /* the memory card, if it is that one */
}

/* One of the screens of the options, as the others of OPTIONS.C: see OptionHandler */
static short OwnOptions(short mode, int first, int count, int header)
{
    static int row, helping, language;
    static Sprite3D *panel, *pad[2];
    char text[2 * LETTERS + 1];
    int pressed = OptionsPreviousButtons == 0 ? OptionsButtons : 0, change = 0, i;
    GsIMAGE image;
    u_long *data;

    if (mode == 1)
    {
        vfree(panel);
        if (language != WalkLanguage)
            ReloadOptions();
        return 0;
    }
    if (mode < 0)
    {
        data = get_tim_from_archive(OptionsImageArchive, OPTION_IMAGE_LARGE_PANEL);
        GetTIMInfo(data, &image);
        LoadTIM(data);
        panel = SetupSprite(0, &image);
        OptionsHeaders[1]->sprite.v = OptionsHeaders[1]->id + OptionsHeaders[1]->sprite.h * header;
        row = helping = 0;
        language = WalkLanguage;
        change = 1;
    }
    else if (helping)
    {
        if (pressed & (PADRright | PADRdown | PADstart))
        {
            MenuSound(0, 4);
            helping = 0;
            change = 1;
            vfree(pad[0]);
            vfree(pad[1]);
            pad[0] = pad[1] = 0;
        }
    }
    else if (pressed & (PADRdown | PADstart))
    {
        MenuSound(0, 4);
        OptionsNextScreen = OPTIONS_MAIN;
        return 1;
    }
    else if (pressed & (PADLup | PADLdown))
    {
        MenuSound(0, 3);
        row = (row + (pressed & PADLup ? count - 1 : 1)) % count;
    }
    else if (pressed & (PADLleft | PADLright | PADRright))
    {
        int more = pressed & PADLleft ? -1 : 1;

        change = 1;
        MenuSound(0, 4);
        switch (first + row)
        {
        case ROW_CONTROL: WalkTank ^= 1; break;
        case ROW_CAMERA: WalkCameraMode = (WalkCameraMode + more + WALK_CAMERAS) % WALK_CAMERAS; break;
        case ROW_VERTICAL: WalkInvertCamera ^= 1; break;
        case ROW_LANGUAGE: WalkLanguage = (WalkLanguage + more + WALK_LANGUAGES) % WALK_LANGUAGES; break;
        case ROW_VOICES: WalkVoices = (WalkVoices + more + WALK_VOICES) % WALK_VOICES; break;
        case ROW_HELP:
            helping = 1;
            change = 0;
            if (WalkLanguage == WALK_JAPANESE)
                DrawLegend(ROW_OPTIONS);
            else
            {
                /* The board with the pad, in two halves as in UpdateControlOptions(): a texture page is 256 across */
                data = get_tim_from_archive(OptionsImageArchive, OPTION_IMAGE_CONTROLLER_PANEL);
                GetTIMInfo(data, &image);
                LoadTIM(data);
                image.pw /= 2;
                for (i = 0; i < 2; i++, image.px += image.pw)
                {
                    pad[i] = SetupSprite(0, &image);
                    pad[i]->sprite.x = i ? pad[i]->sprite.mx : -pad[i]->sprite.mx;
                }
            }
            break;
        }
    }
    for (i = 0; change && i < count; i++)
    {
        OptionText(first + i, text);
        DrawRow(ROW_OPTIONS + i, text);
    }
    if (pad[0] != 0)
    {
        GsSortSprite(&pad[0]->sprite, OTablePt, 9);
        GsSortSprite(&pad[1]->sprite, OTablePt, 9);
        return 0;
    }
    GsSortSprite(&OptionsHeaders[1]->sprite, OTablePt, 9);
    GsSortSprite(&OptionsHelp[0]->sprite, OTablePt, 9);
    GsSortSprite(&panel->sprite, OTablePt, 9);
    for (i = 0; i < (helping ? LEGENDS : count); i++)
        if (helping) /* but the two of R + back and Y + Start, as the board of the others */
        {
            if (i != 2 && i != LEGENDS - 1)
                ShowRow(ROW_OPTIONS + i, i < LEGENDS / 2 ? -56 : 60, -44 + 17 * (i % (LEGENDS / 2) - (i == 3 || i == 4)), 128);
        }
        else
            ShowMiddle(ROW_OPTIONS + i, -6 - 10 * count + 24 * i, i == row ? 128 : 48);
    return 0;
}
static short ControlOptions(short mode) { return OwnOptions(mode, ROW_CONTROL, 4, 0); }
static short LanguageOptions(short mode) { return OwnOptions(mode, ROW_LANGUAGE, 2, 4); }

OptionHandler OptionHandlers[OPTIONS_SCREEN_COUNT] = {UpdateOptionsList, UpdateRecordOptions, UpdateChoiceOptions, UpdateChoiceOptions,
    UpdateVolumeOptions, UpdateSoundTest, ControlOptions, UpdateChoiceOptions, UpdateChoiceOptions, UpdateChoiceOptions, LanguageOptions};

/* What the memory card keeps, which here is a VMU: what the programs of the game leave to one another, and the options of the port */
typedef struct
{
    TLinkInfo state;
    u8 language, voices, tank, camera;
    /* What there was before the editor ends here */
    u8 trial /* 1: when all of the layouts were open */, inverted, spare[2]; /* of the camera: 0, as it always was, in those from before */
    char records[TENCHU_PERSISTENT_STATE_SIZE - sizeof(TLinkInfo)]; /* those of its own missions, which come after the other in the memory */
} Kept;
static Kept kept;

static void Keep(void)
{
    memset(&kept, 0, sizeof(kept));
    kept.state = *MENU_STATE;
    kept.language = WalkLanguage;
    kept.voices = WalkVoices;
    kept.tank = WalkTank;
    kept.camera = WalkCameraMode;
    kept.trial = 2;
    kept.inverted = WalkInvertCamera;
    memcpy(kept.records, tenchu_state + sizeof(TLinkInfo), sizeof(kept.records));
}

/* Returns 0, or -1 if it is not something that Keep() left */
static int Recover(void)
{
    TLinkInfo *state = &kept.state;
    int i, bad = 0;

    for (i = 0; i < N_HIGH_SCORES; i++)
        bad |= state->t_char[i] >= N_PLAYABLE_CHARACTERS || state->t_dani[i] >= N_STAGE_RANKS;
    if (bad || state->magic != MENU_STATE_MAGIC || kept.language >= WALK_LANGUAGES || kept.voices >= WALK_VOICES || kept.tank > 1 ||
        state->CharType >= N_PLAYABLE_CHARACTERS || state->StageNo >= N_STAGE_SCORE_SLOTS ||
        state->Nannido > DIFFICULTY_HARD || state->Stereo > 1 || state->SoundLevel > SOUND_VOLUME_MAX || state->SELevel > SOUND_VOLUME_MAX ||
        state->StageNoMAX[0] > MISSION_COUNT || state->StageNoMAX[1] > MISSION_COUNT)
        return -1;
    memset(state->selItem, 0, sizeof(state->selItem));
    state->layout = STAGE_LAYOUT_RANDOM;
    state->GameRetry = (state->GameRetry & MENU_STATE_RETAIN_ON_LOAD) | MENU_STATE_VISITED;
    if (kept.trial < 2)
        state->GameRetry &= ~MENU_UNLOCK_LAYOUTS;
    *MENU_STATE = *state;
    if (kept.trial)
        memcpy(tenchu_state + sizeof(TLinkInfo), kept.records, sizeof(kept.records));
    WalkLanguage = kept.language;
    WalkVoices = kept.voices;
    WalkTank = kept.tank;
    WalkCameraMode = kept.camera < WALK_CAMERAS ? kept.camera : WALK_CAMERA_NORMAL; /* there were two more */
    WalkInvertCamera = kept.inverted == 1;
    MenuState();
    MENU_STATE->Stereo == SOUND_MODE_MONO ? SsSetMono() : SsSetStereo();
    return 0;
}

/* For the editor, at once. As MenuCard() */
int MenuSave(void)
{
    int result;

    Keep();
    MenuCard(WALK_CARD_SAVE, &kept, sizeof(kept));
    while ((result = MenuCard(WALK_CARD_WAIT, 0, 0)) == WALK_CARD_BUSY)
        ;
    return result;
}

/* Before anything is seen: if there is something kept, that is how it starts */
void MenuRecover(void)
{
    int result;

    MenuCard(WALK_CARD_LOAD, &kept, sizeof(kept));
    while ((result = MenuCard(WALK_CARD_WAIT, 0, 0)) == WALK_CARD_BUSY)
        ;
    if (result == 0 && Recover() < 0)
        AdtMessageBox("the VMU has something else");
}

/* As those of the card of MENU.EXE and MAIN.EXE, for each frame: 0 until it is over, and then 1, or -1 if it could not be */
/* The VMU of the screens of the editor, over what is told here: in the VRAM it goes after the two rows of text */
enum { ROW_VMU = ROW_OPTIONS + 2, VMU_SIDE = 32 };
static void LoadVmu(void)
{
    static u16 pixels[VMU_SIDE * VMU_SIDE];
    u_long *tim = FileRead((u8 *)"K:\\MCARD.TIM");
    GsIMAGE image;
    RECT to;
    int i;

    GetTIMInfo(tim, &image);
    for (i = 0; i < VMU_SIDE * VMU_SIDE; i++)
        pixels[i] = ((u16 *)image.clut)[((u8 *)image.pixel)[i / 2] >> (i & 1) * 4 & 15];
    setRECT(&to, TELOP_VRAM_X, ROW_VMU / ROWS_IN_PAGE * 256 + ROW_VMU % ROWS_IN_PAGE * WALK_GLYPH, VMU_SIDE, VMU_SIDE);
    LoadImage(&to, (u_long *)pixels);
    DrawSync(0);
    vfree(tim);
}
static void ShowVmu(void)
{
    GsSPRITE sprite = {.x = -VMU_SIDE / 2, .y = -60, .w = VMU_SIDE, .h = VMU_SIDE, .tpage = 2 << 7 | ROW_VMU / ROWS_IN_PAGE << 4 | TELOP_VRAM_X / 64,
                       .v = ROW_VMU % ROWS_IN_PAGE * WALK_GLYPH, .scalex = FIXED_ONE, .scaley = FIXED_ONE, .r = 128, .g = 128, .b = 128};

    GsSortSprite(&sprite, OTablePt, 3);
}

static short CardScreen(int operation, int pressed)
{
    enum { WORKING, SAVED, LOADED, ABSENT, EMPTY, FULL, WRONG, GO_ON, TEXTS, SOON = 75 /* frames */ };
    static int busy, result, frames, text;
    static const char *const texts[WALK_LANGUAGES][TEXTS] = {
        {"ACCEDIENDO A LA VMU...", "PARTIDA GUARDADA", "PARTIDA CARGADA", "NO HAY NINGUNA VMU", "NO HAY PARTIDA", "LA VMU EST\xC1 LLENA", "NO SE PUDO COMPLETAR", "A: SEGUIR"},
        {"ACCESSING THE VMU...", "GAME SAVED", "GAME LOADED", "THERE IS NO VMU", "THERE IS NO SAVED GAME", "THE VMU IS FULL", "IT COULD NOT BE DONE", "A: GO ON"},
        {"\x83r\x83W\x83\x85\x83" "A\x83\x8B\x83\x81\x83\x82\x83\x8A\x8Eg\x97p\x92\x86", "\x95\xDB\x91\xB6\x82\xB5\x82\xDC\x82\xB5\x82\xBD", "\x93\xC7\x8D\x9E\x82\xDD\x82\xDC\x82\xB5\x82\xBD", "\x83\x81\x83\x82\x83\x8A\x82\xAA\x82\xA0\x82\xE8\x82\xDC\x82\xB9\x82\xF1", "\x83" "f\x81[\x83^\x82\xAA\x82\xA0\x82\xE8\x82\xDC\x82\xB9\x82\xF1", "\x8B\xF3\x82\xAB\x82\xAA\x82\xA0\x82\xE8\x82\xDC\x82\xB9\x82\xF1", "\x8E\xB8\x94s\x82\xB5\x82\xDC\x82\xB5\x82\xBD", "\x82`\x81" "F\x8C\x88\x92\xE8"},
        {"ACC\xC8S \xC0 LA VMU...", "PARTIE SAUV\xC9" "E", "PARTIE CHARG\xC9" "E", "AUCUNE VMU", "AUCUNE SAUVEGARDE", "LA VMU EST PLEINE", "\xC9" "CHEC", "A: CONTINUER"},
        {"ACCESSO ALLA VMU...", "PARTITA SALVATA", "PARTITA CARICATA", "NESSUNA VMU", "NESSUN SALVATAGGIO", "LA VMU \xC8 PIENA", "NON RIUSCITO", "A: CONTINUA"},
        {"ACESSANDO O VMU...", "JOGO SALVO", "JOGO CARREGADO", "N\xC3O H\xC1 NENHUM VMU", "N\xC3O H\xC1 JOGO SALVO", "O VMU EST\xC1 CHEIO", "N\xC3O FOI POSS\xCDVEL", "A: CONTINUAR"}};
    int asked = ChoiceCardOperation != 0; /* in the options; else it is after a mission, and only what goes wrong is told */

    if (!busy)
    {
        busy = 1;
        frames = 0;
        result = WALK_CARD_BUSY;
        DrawRow(ROW_OPTIONS, texts[WalkLanguage][text = WORKING]);
        LoadVmu();
        if (operation == WALK_CARD_SAVE)
            Keep();
        MenuCard(operation, &kept, sizeof(kept));
    }
    else if (result == WALK_CARD_BUSY)
    {
        if ((result = MenuCard(WALK_CARD_WAIT, 0, 0)) != WALK_CARD_BUSY)
        {
            int language = WalkLanguage;

            if (operation == WALK_CARD_LOAD && result == 0 && Recover() < 0)
                result = WALK_CARD_WRONG;
            if (language != WalkLanguage)
                ReloadOptions();
            text = result == WALK_CARD_NONE ? ABSENT : result == WALK_CARD_EMPTY ? EMPTY : result == WALK_CARD_FULL ? FULL
                 : result != 0 ? WRONG : operation == WALK_CARD_LOAD ? LOADED : SAVED;
            DrawRow(ROW_OPTIONS, texts[WalkLanguage][text]);
            DrawRow(ROW_OPTIONS + 1, texts[WalkLanguage][GO_ON]);
        }
    }
    else if (++frames > 1 && ((pressed & (PADRright | PADRdown | PADstart)) || (!asked && (result == 0 || frames > SOON))))
    {
        busy = 0;
        return result == 0 ? 1 : -1;
    }
    ShowVmu();
    ShowMiddle(ROW_OPTIONS, -14, 128);
    if (result != WALK_CARD_BUSY)
        ShowMiddle(ROW_OPTIONS + 1, 20, 80);
    return 0;
}
s16 update_card_screen_(s32 pressed) { return CardScreen(WALK_CARD_SAVE, pressed); }
short UpdateLoadCardScreen(int pressed) { return CardScreen(WALK_CARD_LOAD, pressed); }

/* The codes of the game: the two tables, that of MENU.EXE and that of MAIN.EXE but for the last one, which is a menu for who made it.
 * What there is to do, and then the buttons, the last one first */
static const u16 menu_codes[][8] = {{0x100, 0x1010, 0x2010, 0x4010, 0x8010, 0x18, 0x14, CHEAT_COMMAND_END},
    {0x400, 0x1080, 0x8080, 0x4080, 0x2080, 0x88, 0x84, CHEAT_COMMAND_END}, {0x800, 0x2080, 0x8080, 0x1080, 0x4080, 0x88, 0x84, CHEAT_COMMAND_END}};
static const u16 game_codes[][8] = {{CHEAT_ITEM_CAP, 0x8010, 0x4010, 0x2010, 0x1010, 0x18, 0x14, CHEAT_COMMAND_END},
    {CHEAT_ITEM_REFILL, 0x8010, 0x2010, 0x4010, 0x1010, 0x18, 0x14, CHEAT_COMMAND_END},
    {CHEAT_ITEM_UNLOCK, 0x1080, 0x2080, 0x4080, 0x8080, 0x88, 0x84, CHEAT_COMMAND_END}, {CHEAT_QUIT, 0x900, CHEAT_COMMAND_END},
    {CHEAT_ARMOUR, 0x2000, 0x8000, 0x1000, 0x4000, 0x8, 0x4, CHEAT_COMMAND_END}, {CHEAT_REVIVE, 0x1000, 0x8000, 0x4000, 0x2000, 0x8, 0x4, CHEAT_COMMAND_END}};
CheatCommandSequence *CHEAT_COMMANDS_[N_CHEAT_COMMAND_TABLE_ENTRIES];
unsigned short PAD_HISTORY_[N_CHEAT_HISTORY_ENTRIES];
static void Codes(const u16 (*codes)[8], int count)
{
    int i;

    for (i = 0; i < N_CHEAT_COMMAND_TABLE_ENTRIES; i++)
        CHEAT_COMMANDS_[i] = i < count ? (CheatCommandSequence *)codes[i] : 0;
}

/* By MISSION.C: each mission opens the next one, and each layout too. Returns 0 to go back */
static int ChooseMission(void)
{
    int chosen = SelectMenuMission() >= 0;

    if (chosen)
    {
        WalkLayout = 1 + STAGE_LAYOUT_NUMBER;
        StageID = CHOSEN_STAGE;
    }
    return chosen;
}

int MenuVolume(int voice) { return voice ? MENU_STATE->SELevel : MENU_STATE->SoundLevel; }
int MenuMono(void) { return MENU_STATE->Stereo == SOUND_MODE_MONO; }

/* As main() of MENU.EXE */
int MenuTitle(void)
{
    MotionFile sounds = ReadFile("menu/stage9r.vab");
    short selection;
    int training;

    MenuState();
    if (WalkSound(&sounds) < 0)
        SystemOut((unsigned char *)"BAD SOUNDS OF THE MENU");
    WalkMenu = 1;
    NewFade();
    Codes(menu_codes, COUNT(menu_codes));
    GsInitCoordinate2(0, &World.locate);
    GameRetry &= ~GAME_RETRY_REPLAY;
    for (;;)
    {
        selection = RunTitleMenu();
        if (selection < 0) /* nobody chose anything for a while */
            PlayMovie(WALK_OPENING);
        else if (selection == MENU_EDITOR)
        {
            RunTrial();
            sounds = ReadFile("menu/stage9r.vab");
            if (WalkSound(&sounds) < 0)
                SystemOut((unsigned char *)"BAD SOUNDS OF THE MENU");
            NewFade();
            Codes(menu_codes, COUNT(menu_codes));
            GsInitCoordinate2(0, &World.locate);
        }
        else if (selection == MENU_OPTIONS)
        {
            int voices = WalkVoices;
            Kept before;

            Keep();
            before = kept;
            RunOptionsMenu();
            MenuState();
            Keep();
            if (gfMemory && memcmp(&before, &kept, sizeof(kept)) != 0)
            {
                int working;

                do
                {
                    StartDrawing();
                    working = update_card_screen_(GetRealPad(0)) == 0;
                    EndDrawing(0);
                } while (working);
            }
            if (WalkVoices != voices && (sounds = ReadFile("menu/stage9r.vab"), WalkSound(&sounds)) < 0)
                SystemOut((unsigned char *)"BAD SOUNDS OF THE MENU");
        }
        if (selection != 0 && selection != MENU_TRAINING)
            continue;
        training = selection == MENU_TRAINING;
        do
        {
            CharacterSprites[2] = 0; /* that of the last time */
            choosing = 1;
            selection = SelectMenuCharacter();
            choosing = 0;
            MENU_STATE->CharType = selection < 0 ? 0 : selection;
        } while (selection >= 0 && !training && !ChooseMission());
        if (selection >= 0)
            break;
    }
    if (training)
    {
        CHOSEN_STAGE = StageID = STAGE_ID_TRAINING;
        STAGE_LAYOUT_NUMBER = 0;
        WalkLayout = 1;
        PlayMovie(WALK_TRAINING);
    }
    return CHOSEN_CHARACTER = selection;
}

/* From CreateStage() */
void MenuLoading(void)
{
    u_long *data = FileRead((u8 *)(WalkLanguage == WALK_JAPANESE ? "K:\\TITLE_J.TIM" : "K:\\TITLE_E.TIM"));
    BackGround *ground = load_background_(data);
    int i;

    vfree(data);
    SetDispMask(1);
    for (i = 0; i < 2; i++) /* the second one shows the first */
    {
        StartDrawing();
        DrawBG(ground);
        EndDrawing(0);
    }
    DisposeBG(ground);
}

void MenuItems(int layout)
{
    WalkMenu = 1;
    Codes(game_codes, COUNT(game_codes));
    STAGE_LAYOUT_NUMBER = layout;
    ResetInventory();
    BriefingAndInventorySelectionScreen();
    StartDrawing(); /* black, while the textures come back */
    EndDrawing(0);
}
