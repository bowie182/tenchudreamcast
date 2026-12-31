/* The mission editor, "TENCHU TORA NO MAKI": the program TRIAL.EXE of the disc, by its own code (see trial_game.h), over the engine that the
 * other files have already: one of its missions is a stage whose map is made here, from squares, and which WalkStep() runs. Its screens
 * are as those of menu.c. What it saved in the memory card goes to the VMU, a file for each mission, so that they can be given to others. */
#include "../trial.exe/trial.exe.h"
#include "../trial.exe/card.h"
#include "../trial.exe/mission_menu.h"
#include "../trial.exe/mission_editor.h"
#include "../trial.exe/mission_hud.h"
#include "../trial.exe/results.h"
#include "../trial.exe/telop.h"
#include "../trial.exe/terrain_geometry.h"
#include "../trial.exe/text_entry.h"
#include "../trial.exe/traps.h"
#include "action.h"
#include "appear.h"
#include "effect.h"
#include "font.h"
#include "humanoid.h"
#include "images.h"
#include "infoview.h"
#include "item.h"
#include "memcard.h"
#include "misc.h"
#include "music.h"
#include "padcmd.h"
#include "sound.h"
#include "think.h"
#include "timpack.h"
#include "tmdfile.h"
#include "tmdfast.h"

#include "qr.h"
#include "walk.h"

extern void *malloc(size_t size), *realloc(void *memory, size_t size), free(void *memory);
extern int sprintf(char *out, const char *format, ...), printf(const char *format, ...), memcmp(const void *a, const void *b, size_t size);
extern int abs(int a);
/* menu.c, walk.c and draw.c */
extern MotionFile ReadFile(const char *name);
extern void PlaySong(int id, int repeats);
extern int MenuCard(int operation, void *data, int size), MenuSave(void);
extern short MenuSound(Humanoid *from, short id), MenuSoundEx(VECTOR *from, short id);
extern void _PlayMusic(int track, int mode), return_to_menu_(void);
extern void WalkTrialClear(void), WalkTrialReady(void), WalkTrialBegin(void);
extern unsigned GamePad(void);
extern int TypedKey(void);
extern void ShowStage(const MotionFile *map, const WalkProp *props, int count);
extern void DrawQuads(const SVECTOR *vertex, const TMD_P_TNG4 *quad, int count);
#define COUNT(array) (sizeof(array) / sizeof((array)[0]))

/* The globals of TRIAL.EXE */
card_result TrialCardStatus; DIRENTRY TrialCardDirectory[TRIAL_CARD_DIRECTORY_CAPACITY]; s16 TrialCardCheckState; s16 TrialCardCheckPage;
s16 TrialCardCheckRetry; s16 TrialCardDeleteState; s16 TrialCardDeletePage; s16 TrialCardDeleteWait; s16 TrialCardLoadState;
s16 TrialCardLoadPage; s16 TrialCardLoadRetry; s32 TrialCardDirectoryCursor; s16 TrialCardSaveState; s16 TrialCardSavePage;
s16 TrialCardSaveRetry; u32 TrialCardPendingChecksum; u32 TrialCardPreviousChecksum; s16 TrialCardOverwriteGame;
TrialMissionData TrialMission; ModelType *TrialTerrainChunks[TRIAL_TERRAIN_CHUNKS * TRIAL_TERRAIN_CHUNKS];
TrialTerrainOrnament TrialTerrainOrnaments[TRIAL_TERRAIN_ORNAMENT_CAPACITY]; TrialTileDefinition *TrialTileDefinitions;
s16 TrialTileDefinitionCount; TrialTileTexture *TrialTileTextures; OrnamentType **TrialThemeOrnaments; BackGround *TrialEditorBackground;
s32 TrialEditorViewAngle; u32 TrialEditorChecksum; s16 TrialEditorModified; s16 TrialTerrainOrnamentCount; s16 TrialTerrainHeightSkew;
ModelType *TrialEditorTileModel; s16 TrialTerrainVertexCount; SVECTOR *TrialTerrainVertices; s16 TrialTerrainPrimitiveCount;
s32 TrialEditorCommandButtons, TrialEditorPreviousCommandButtons; GsSPRITE TrialEditorCommandLabels[TRIAL_EDITOR_COMMAND_COUNT];
GsSPRITE TrialEditorCommandBackground; GsSPRITE TrialEditorResumeHint; GsSPRITE TrialEditorConfirmButtons;
GsSPRITE TrialEditorScrollArrows[4]; TrialEditorCursorSprites TrialEditorCursors; GsSPRITE TrialPatrolArrows[8];
GsSPRITE TrialPatrolWaitDigits[10]; POLY_FT4 TrialPreviewDirectionQuad; TrialMapCell TrialEditorMap[TRIAL_MAP_HEIGHT][TRIAL_MAP_WIDTH];
char TrialPatrolCountText[8]; GsSPRITE TrialTimerDigits[11]; GsSPRITE TrialTimeNotices[4]; GsSPRITE TrialFailureBanner;
GsSPRITE TrialEnemyCandles[3]; ArcFile *TrialPreviewArchive; TrialImagePanel *TrialMissionListPanel; Sprite3D *TrialMissionDetailsFrame;
Sprite3D *TrialThemePreviewSprite; Sprite3D *TrialListArrows; Sprite3D *TrialListHelp; Sprite3D *TrialListTitle;
Sprite3D *TrialListHighlight; Sprite3D *TrialCharacterPortraits[N_PLAYABLE_CHARACTERS]; BackGround *TrialCharacterBackground;
BackGround *TrialConfirmationBackground; Sprite3D *TrialOptionArrows[2]; ArcFile *TrialSettingsArchive; ArcFile *TrialSettingsPreviewArchive;
BackGround *TrialSettingsBackground; Sprite3D *TrialOptionCursor; Sprite3D *TrialOptionThemeLabels; Sprite3D *TrialOptionObjectiveLabels;
Sprite3D *TrialOptionStealthLabels; Sprite3D *TrialOptionHeading; Sprite3D *TrialOptionHelp; Sprite3D *TrialOptionThemePreview;
u_long TrialResultsButtons; s32 TrialRecordRank, TrialResultTime; u_long TrialResultsNewButtons;
TrialImagePanel *TrialSuccessPanel, *TrialFailurePanel; GsSPRITE *TrialSuccessDigits[2], *TrialFailureDigits;
ArcFile *TrialSuccessArchive, *TrialFailureArchive; u32 TrialSuccessTextFrames, TrialFailureTextFrames;
s32 TrialSuccessTitleX, TrialFailureTitleX; TmdTexturedGouraudQuadRecord *TrialTerrainPrimitives; TrialTextCursor *TrialKeyboardCursor;
TrialTextCursor *TrialEditedTextCursor; u16 *TrialBlankGlyph; TrialGlyphPage TrialKanjiPage;
TrialGlyphPage TrialTextPages[TRIAL_TEXT_CATEGORY_COUNT]; TrialKanjiRange TrialKanjiRanges[45]; BackGround *TrialTextBackground;
Sprite3D *TrialTextPanels; Sprite3D *TrialTextHeading; Sprite3D *TrialTextScrollArrows[2]; Sprite3D *TrialTextCategoryButtons[5];
Sprite3D *TrialTextCategorySprites[5]; Sprite3D *TrialTextShoulderButtons[4]; POLY_FT4 *TrialKeyboardQuad, *TrialEditedTextQuad;
ArcFile *TrialTextArchive; u_long TrialTextButtons; RECT TrialKeyboardArea, TrialEditedTextArea;
TrialSavedKanjiIndex TrialKanjiIndexSelection; u8 TrialTrapMap[TRIAL_MAP_WIDTH * TRIAL_MAP_HEIGHT]; s16 TrialLastTriggerX, TrialLastTriggerZ;
game_language TrialPreviousLanguage; ArcFile *TrialImageArchive; char TrialTextEntry[32]; Sprite3D *TrialMenuCursor;
BackGround *TrialMenuBackground; TrialMissionSelection TrialSelectedMission; TMD_P_TNG4 TrialEditorTilePrimitives[21];
Sprite3D *TrialFadeSprite; ArcFile *TrialNewRecordArchive; BackGround *TrialNewRecordBackground; GsSPRITE *TrialNewRecordDigits;
u_long TrialTextNewButtons, TrialTextRepeatedButtons; short TrialTextRepeatTicks, TrialTextCursorVisible;
SVECTOR TrialEditorTileVertices[32];
struct { NodeIndexType levels[11]; AreaNodeType nodes[TRIAL_MAP_WIDTH * TRIAL_MAP_HEIGHT + TRIAL_TERRAIN_ORNAMENT_CAPACITY]; } TrialCollisionMap;
s16 TrialEditorCenterX = 16, TrialEditorCenterZ = 16, TrialEditorCommandSelection = 1, TrialEditorMode = 1;
short TrialRemainingEnemies = -1, TrialTimeNoticeIndex = -1, TrialTimeNoticeTicks = -1;
s16 TrialTerrainBrightness = 0x80, TrialTerrainScale = 1000;
u8 TrialLatinOffsets[76], TrialKatakanaOffsets[96], TrialHiraganaOffsets[96], TrialKanjiIndexOffsets[68], TrialKanjiIndexRanges[96];
u16 TrialSpecialGlyphCodes[12];
char path_trial_image_archive[] = "K:\\TRIAL.ARC", path_trial_previews[] = "K:\\MPRV.ARC";
char fmt_trial_card_mission_name[] = "M%07x", fmt_trial_card_path[] = "%s%07x", fmt_trial_card_pattern[] = "%s";
char TrialCardMissionPrefix[] = "M", TrialCardMissionPattern[] = "M*", TrialCardGamePath[] = "TENCHU", TrialCardGameFilename[] = "TENCHU", TrialCardAllFiles[] = "*";
char TrialTileLabelText[64], TrialPatrolLabelText[64];
/* And those of the screen of the card, of MAIN.EXE too */
u8 *McardHelp, *McardPageText;
u_long *McardVramSave;
Sprite3D *McardSprite, *McardButtons[N_MCARD_BUTTON_SPRITES];
s16 McardStateFlag, InfoViewPauseEnabled;
s32 McardPageNow, McardAnswered, SlightPoint;

int WalkTrial, WalkPlaying;
static int leaving; /* the mission, from its pause */

/* Its data, from tools/extract.py; addresses from tenchu-decomp/config/symbols.trial.exe.txt */
static const struct { u32 address, size; } slices[] = {{0x80011000, 0x1000}, {0x80085000, 0xB000}, {0x80097000, 0x1000}};
static const struct { void *to; u32 address, size; } imports[] = {
#define IMPORT(name, address) {(void *)&name, address, sizeof(name)}
    IMPORT(TrialLatinOffsets, 0x8008e898), IMPORT(TrialKatakanaOffsets, 0x8008e8e4), IMPORT(TrialHiraganaOffsets, 0x8008e944),
    IMPORT(TrialKanjiIndexOffsets, 0x8008e9a4), IMPORT(TrialKanjiIndexRanges, 0x8008e9e8), IMPORT(TrialSpecialGlyphCodes, 0x8008ea48)};
enum { HUMANS = 0x80089dc0, HUMAN_ROWS = 79, APPEARANCES = 0x80087dbc /* by theme, from 1 */ };
static MotionFile tables;

static void *At(u32 address)
{
    u8 *slice = tables.data;
    int i;

    for (i = 0; i < COUNT(slices); slice += slices[i++].size)
        if (address - slices[i].address < slices[i].size)
            return slice + (address - slices[i].address);
    SystemOut((unsigned char *)"BAD POINTER IN TRIAL.EXE");
    return 0;
}

/* Files. The theme of a map keeps how large they are only in what vsize() says, so these are remembered: the squares, the text of the card
 * and the last thing that LoadTrialEditorTheme() asked for, which is its list of ornaments */
static struct { void *memory; u32 size; } known[3];
enum { KNOWN_SQUARES, KNOWN_TEXT, KNOWN_ORNAMENTS };

void *TrialRealloc(void *memory, u32 size);
void *TrialFileRead(char *path)
{
    char name[40];
    const char *file = path;
    MotionFile read;
    int i, end;

    for (i = 0; path[i] != 0; i++)
        if (path[i] == '\\')
            file = path + i + 1;
    if (strlen(file) > 24)
        SystemOut((unsigned char *)path);
    strcpy(name, "menu/");
    for (i = 5; *file != 0; i++, file++)
        name[i] = *file >= 'A' && *file <= 'Z' ? *file + 32 : *file;
    name[end = i] = 0;
    if (strcmp(name + end - 4, ".tmd") == 0)
    {
        char model[40];

        strcpy(name + end - 4, ".mad");
        sprintf(model, "theme/%s", name + 5);
        return FileRead((u8 *)model);
    }
    read = ReadFile(strcmp(name, "menu/common.tpd") == 0 ? "trial/common.tpd" : name);
    i = strcmp(name + end - 4, ".lnd") == 0 ? KNOWN_SQUARES : KNOWN_TEXT;
    if (i == KNOWN_SQUARES || strcmp(name + end - 4, ".txt") == 0)
        known[i].memory = read.data, known[i].size = read.size;
    if (i == KNOWN_SQUARES) /* it looks at what the last one is, that of an empty square, without there being so many */
    {
        const u32 all = (TRIAL_TILE_INDEX_MASK + 1) * sizeof(TrialTileDefinition);

        if (read.size > all)
            SystemOut((unsigned char *)path);
        known[i].memory = read.data = TrialRealloc(read.data, all);
        memset((u8 *)read.data + read.size, 0, all - read.size);
    }
    return read.data;
}
unsigned long TrialSize(void *memory)
{
    int i;

    for (i = 0; i < COUNT(known); i++)
        if (known[i].memory == memory)
            return known[i].size;
    return 0;
}
void *TrialAlloc(u32 size)
{
    known[KNOWN_ORNAMENTS].size = size;
    return known[KNOWN_ORNAMENTS].memory = valloc(size);
}
/* The game writes to the first square of a part of the map even if there is none */
void *TrialRealloc(void *memory, u32 size)
{
    memory = realloc(memory, size < 16 ? 16 : size);
    if (memory == 0)
        SystemOut((unsigned char *)"NO MEMORY");
    return memory;
}
/* It frees what is before the model, the start of a .TMD */
OrnamentType *TrialLoadOrnament(u_long *model)
{
    enum { START = sizeof(TMDFile) - sizeof(TmdObjectRecord) };
    u8 *copy = valloc(START + sizeof(WalkModel));

    return LoadOrnament(memcpy(copy + START, model, sizeof(WalkModel)));
}
/* The squares are of the libraries of the PS1, which keep the object and not the file, and not of draw.c */
ModelType *TrialLoadModel(u_long *file)
{
    ModelType *model = LoadModel(file);

    model->object.tmd = (u_long *)((TMDFile *)file)->data.objects;
    return model;
}
void TrialUpdateOrnament(OrnamentType *ornament, short rotation)
{
    SVECTOR turn = {0, rotation, 0, 0};

    RotMatrixYXZ(&turn, &ornament->locate.coord);
    ornament->locate.flg = 0;
}
void UpdateCoordinate2(ModelType *model)
{
    RotMatrix(&model->rotate, &model->locate.coord);
    model->locate.flg = 0;
}
void TrialStoreImage(RECT *from, u_long *pixels) { memset(pixels, 0, from->w * from->h * 2); } /* nothing is under the screen of the card */
void InitGraphicsSystem(void) /* what 3DCTRL.C does that is of use here */
{
    WalkWide = 0;
    GsInitCoordinate2(0, &World.locate);
    UpdateCoordinate(&World);
    SlightPoint = 150;
    GsSetProjection(PROJECTION_DISTANCE);
    memset(&ViewInfo, 0, sizeof(ViewInfo));
    ViewInfo.vpz = -1000;
    ViewInfo.super = &World.locate;
    GsSetRefView2(&ViewInfo);
}

/* As GetTIMpackInfo() of IMAGES.C; that of walk.c is only for the poem */
short TrialPackInfo(u_long *data, GsIMAGE *image, int index) { return GetTIMInfo((u_long *)((u8 *)data + 8 + data[2 + index]), image); }

Sprite3D *load_archive_sprite_(ArcFile *archive, int index)
{
    u_long *data = get_tim_from_archive(archive, index);
    GsIMAGE image;

    GetTIMInfo(data, &image);
    LoadTIM(data);
    return SetupSprite(0, &image);
}

/* Sounds: they are only of somebody in the missions */
short TrialSound(Humanoid *from, short id) { return WalkMenu ? MenuSound(from, id) : Sound(from, id); }
short TrialSoundEx(VECTOR *from, short id) { return from == 0 || WalkMenu ? MenuSoundEx(from, id) : SoundEx(from, id); }
void TrialSetupSoundEffect(character_kind character, short theme)
{
    char name[24];
    MotionFile bank;

    if (theme < 0 || theme >= TRIAL_THEME_COUNT)
        return; /* those that there are already */
    sprintf(name, "trial/%d%c.vab", theme + 1, character == RIKIMARU_0 ? 'r' : 'a');
    bank = ReadFile(name);
    if (WalkSound(&bank) < 0)
        SystemOut((unsigned char *)name);
}
/* The cues from 100 on are of TORA.XA, and tools/extract.py keeps them from 200 on */
void TrialPlayMusic(int track, int mode)
{
    if (track >= MUSIC_CUE_TORA_FIRST)
        PlaySong(track - MUSIC_CUE_TORA_FIRST + VOICE_ID_TORA_BASE, 0);
    else
        _PlayMusic(track, mode);
}

/* Who there is, and how everybody moves, in a theme (from 1), or nobody any more (-1) */
void TrialSetupAppearance(character_kind character, short theme)
{
    static MotionFile before[3];
    MotionFile files[3];
    char name[24];
    int i;

    WalkTrialClear();
    if (theme < 0)
        return;
    if (WalkTables(0) < 0) /* those of MAIN.EXE again, and then the ones that are others */
        SystemOut((unsigned char *)"BAD TABLES");
    memcpy(HumanData, At(HUMANS), HUMAN_ROWS * sizeof(HumanDataType));
    for (i = 0; HumanData[i].type != CHARACTER_KIND_END; i++)
    {
        HumanData[i].name = At((u32)HumanData[i].name);
        HumanData[i].mtbl = At((u32)HumanData[i].mtbl);
        HumanData[i].mtbl->motion = 0;
        HumanData[i].model = 0;
    }
    for (i = 1; i <= TRIAL_THEME_COUNT; i++)
        StageAppearance[i] = At(((u32 *)At(APPEARANCES))[i]);
    NowStage = theme;
    CHOSEN_CHARACTER = character;
    files[0] = ReadFile("trial/common.amd");
    files[1] = ReadFile(character == RIKIMARU_0 ? "trial/RIKIMARU.amd" : "trial/AYAME.amd");
    sprintf(name, "trial/%d.amd", theme);
    files[2] = ReadFile(name);
    if (MotionLoad(&files[0], &files[1], &files[2]) < 0)
        SystemOut((unsigned char *)"BAD MOTIONS");
    for (i = 0; i < 3; i++)
    {
        free(before[i].data);
        before[i] = files[i];
    }
    SetupMotionRegist(MOTcommon);
}

/* The images of the game in the VRAM, and with them what the engine makes only once */
void TrialInitializeImage(void)
{
    MotionFile images = ReadFile("images.tpd");

    if (DrawImages(&images) < 0)
        SystemOut((unsigned char *)"BAD IMAGES");
    leaving = 0; /* for each mission: RunTrialMission() asks before its first step, and what the last one left would end this one at once */
    LoadTIMpackAndFree(images.data);
    WalkTrialReady();
}

/* The one that is not as those of draw.c, straight for the GPU */
void TrialSortSprite(GsSPRITE *sprite, short transparent, GsOT *ot, int priority)
{
    GsSPRITE copy = *sprite;

    copy.mx = copy.my = 0;
    copy.rotate = 0;
    copy.scalex = copy.scaley = FIXED_ONE;
    copy.attribute &= ~(GS_ATTR_SEMITRANS_MASK | GS_ATTR_HIDDEN);
    if (transparent)
        copy.attribute |= GS_ATTR_SEMITRANS_ENABLE;
    GsSortSprite(&copy, ot, priority);
}

/* The game does not look at whether the floor is an ornament, as it never puts one there, and those have no textures. A mission of another
 * person could */
void TrialValidateMap(void)
{
    int i;

    for (i = 0; i < TRIAL_MAP_HEIGHT * TRIAL_MAP_WIDTH; i++)
    {
        u8 *cell = TrialEditorMap[0][i];

        if (cell[0] != TRIAL_EMPTY_TILE && TrialTileDefinitions[cell[0] & TRIAL_TILE_INDEX_MASK].flags & TRIAL_TILE_ORNAMENT_MASK)
            cell[0] = TRIAL_EMPTY_TILE;
    }
    ValidateTrialEditorMap();
}

/* The map of the mission, or of the preview, as a file of the models of a stage, which main.c draws as any other one: the parts that the game
 * makes, whose models have pointers and not offsets. The ornaments are of the theme, and some move */
typedef struct { short parent, id, x, y, z, pad; u32 model; } Part;
typedef struct { u32 vertices, vertex_count, normals, normal_count, primitives, primitive_count; s32 scale; } Linked;
static void ShowMap(void)
{
    enum { PARTS = TRIAL_TERRAIN_CHUNKS * TRIAL_TERRAIN_CHUNKS, START = sizeof(TMDFile) - sizeof(TmdObjectRecord), SQUARE = sizeof(TMD_P_TNG4) };
    static WalkProp props[TRIAL_TERRAIN_ORNAMENT_CAPACITY];
    MotionFile map;
    Part *part;
    u8 *out;
    u32 at = PARTS * sizeof(Part);
    int i, j;

    for (i = 0, map.size = 8 + at; i < PARTS; i++)
    {
        const TmdObjectRecord *object = (TmdObjectRecord *)TrialTerrainChunks[i]->object.tmd;

        map.size += START + sizeof(Linked) + object->linked.vertex_count * sizeof(SVECTOR) + object->linked.primitive_count * SQUARE;
    }
    map.data = vcalloc(map.size, 0);
    out = (u8 *)map.data + 8;
    ((short *)map.data)[2] = PARTS;
    part = (Part *)out;
    for (i = 0; i < PARTS; i++, part++)
    {
        const long *place = TrialTerrainChunks[i]->locate.coord.t;
        const TmdObjectRecord *object = (TmdObjectRecord *)TrialTerrainChunks[i]->object.tmd;
        Linked *linked = (Linked *)(out + at + START);

        part->parent = -1;
        part->id = i;
        part->x = place[0] / 10; /* as in those of the disc */
        part->z = place[2] / 10;
        part->model = at;
        linked->vertices = sizeof(*linked);
        linked->vertex_count = object->linked.vertex_count;
        linked->primitives = linked->vertices + linked->vertex_count * sizeof(SVECTOR);
        linked->primitive_count = object->linked.primitive_count;
        memcpy((u8 *)linked + linked->vertices, object->linked.vertices, linked->vertex_count * sizeof(SVECTOR));
        memcpy((u8 *)linked + linked->primitives, object->linked.primitives, linked->primitive_count * SQUARE);
        for (j = 0; j < linked->primitive_count; j++) /* the game leaves how many there are in the first one */
            *(u32 *)((u8 *)linked + linked->primitives + j * SQUARE) = TMD_PRIM_GT4 << 24 | 1 << 16 | 10 << 8 | 12;
        at += START + linked->primitives + linked->primitive_count * SQUARE;
    }
    for (i = 0; i < TrialTerrainOrnamentCount; i++)
    {
        props[i].model = (const WalkModel *)TrialThemeOrnaments[TrialTerrainOrnaments[i].model_rotation & 0xff]->object.tmd;
        props[i].place = &TrialTerrainOrnaments[i].x;
        props[i].turn = (TrialTerrainOrnaments[i].model_rotation >> 8) * 1024;
    }
    ShowStage(&map, props, TrialTerrainOrnamentCount);
}
void TrialMissionChunks(short mode)
{
    UpdateTrialTerrainChunks(mode);
    if (mode != 0)
        ShowMap();
}
void TrialPreviewChunks(short mode)
{
    WalkTrialClear(); /* so there is nobody to draw */
    TrialMissionChunks(mode);
    WalkMenu = mode == 0;
}

/* RunTrialMission.c */
#define NOTHING(name) void name(void) {}
NOTHING(TrialNothing) NOTHING(TrialNothing1) NOTHING(TrialNothing2) NOTHING(TrialNothing3) NOTHING(TrialNothing4)
NOTHING(TrialNothing5) NOTHING(TrialNothing6) NOTHING(TrialNothing7) NOTHING(TrialNothing8) NOTHING(TrialNothing9)
static void ForgetText(void);
void TrialStep(void)
{
    if (WalkMenu)
    {
        ForgetText(); /* the legend of the pause has its place in the VRAM */
        WalkTrialBegin();
    }
    WalkStep(GamePad());
}
/* The screens fade to black, and go round once more without the fade before they end: the PS1 puts out the display then, and here that frame
 * was seen, bright, until the next one was loaded. It is not drawn, and there is nothing to draw until the next StartDrawing() */
static int dark;
void TrialDisplay(int on)
{
    dark = 0;
    if (!on)
        StartDrawing();
}
void TrialEndScreen(short sync)
{
    enum { NOT_NOW = 0x7000 /* DrawTrialScreenFade() moves it each time */ };
    GsSPRITE *fade = TrialFadeSprite != 0 ? &TrialFadeSprite->sprite : 0;

    if (fade != 0 && fade->y != NOT_NOW)
    {
        dark = fade->r >= 128;
        fade->y = NOT_NOW;
    }
    else if (dark)
    {
        dark = 0;
        StartDrawing();
    }
    EndDrawing(sync);
}
void TrialEndStep(short sync)
{
    WalkPlaying = 1;
    EndDrawing(sync);
    WalkPlaying = 0;
}
long TrialLeaving(int port) { return leaving ? PADselect | PADstart : 0; }
/* From the pause of INFOVIEW.C, which on the PS1 goes on to the title from there */
void LeavePause(void)
{
    if (WalkTrial)
        leaving = 1;
    else
        return_to_menu_();
}

/* The pads. The console has neither L2, R2 nor select: L and R choose what to put, Y previews and Start opens the commands */
long TrialEditorPad(int port)
{
    long pad = GetRealPad(port), as = pad & (PADLup | PADLdown | PADLleft | PADLright | PADRright | PADRdown | PADRleft);

    return as | (pad & PADL1 ? PADL2 : 0) | (pad & PADR1 ? PADR2 : 0) | (pad & PADRup ? PADL1 : 0) | (pad & PADstart ? PADselect : 0);
}
/* L and R go from one kind of letters to another, X and Y along the text; in the list of the kanji Y goes to where it says */
static u16 LetterOf(int key) /* the other way round of Letter() */
{
    static const struct { char key; u16 code; } others[] = {{' ', 0x8140}, {'.', 0x8144}, {':', 0x8146}, {'?', 0x8148}, {'!', 0x8149}, {'/', 0x815E}, {'-', 0x817C}, {'*', 0x8196}};
    int i;

    if (key >= '0' && key <= '9')
        return 0x824F + key - '0';
    if (key >= 'A' && key <= 'Z')
        return 0x8260 + key - 'A';
    if (key >= 'a' && key <= 'z')
        return 0x8281 + key - 'a';
    for (i = 0; i < COUNT(others); i++)
        if (key == others[i].key)
            return others[i].code;
    return 0;
}
/* What is typed goes in as the button that does it, pressed again. For a letter, the one under the cursor is that one for a step */
long TrialTextPad(int port)
{
    static u16 *under, was, category;
    int key = TypedKey();
    long pad = GetRealPad(port), as = pad & (PADLup | PADLdown | PADLleft | PADLright | PADRright | PADRdown | PADRup | PADstart), typed = 0;
    u16 letter;

    if (under != 0)
    {
        *under = was;
        TrialKeyboardCursor->category = category;
        under = 0;
    }
    if (key == '\n' || key == '\r' || key == 27)
        typed = PADstart;
    else if (key == '\b' || key == 127)
        typed = PADRdown;
    else if (key == WALK_KEY_LEFT)
        typed = PADL1;
    else if (key == WALK_KEY_RIGHT)
        typed = PADR1;
    else if ((letter = LetterOf(key)) != 0 && !(pad & PADstart))
    {
        under = TrialKeyboardCursor->current;
        was = *under;
        category = TrialKeyboardCursor->category;
        *under = letter;
        TrialKeyboardCursor->category = TRIAL_TEXT_LATIN;
        typed = PADRright;
    }
    TrialTextNewButtons &= ~typed;
    return typed | as | (pad & PADL1 ? PADL2 : 0) | (pad & PADR1 ? PADR2 : 0) | (pad & PADRleft ? PADL1 : 0) | (pad & PADRup ? PADR1 : 0);
}
/* It loads over the images of the screen that goes on being seen: on the PS1 that one is another part of the VRAM, here it is drawn from them */
void TrialLoadMission(short character, short mode)
{
    FadeOutDirect(32, 2, 8, 8, 8);
    StartDrawing(); /* nothing, for the next one */
    SetupTrialMission(character, mode);
}
static void ShowLegend(void);
long TrialCommandsPad(int port)
{
    if (TrialEditorPreviousCommandButtons != TrialEditorCommandButtons)
        VSync(2); /* the second time: it waits until nothing is pressed, and here that is only known with each frame */
    else
        ShowLegend();
    return GetRealPad(port);
}

/* The text. On the PS1 its letters come from the ROM, in Japanese; here from the console or from font.bin, as the subtitles. Each line has a
 * strip of the VRAM, of 16 colours, where neither the screens nor the stages have anything, and stays there while it is asked for */
enum { STRIP = 512 /* texels */, STRIPS = 14, STRIP_X = 768, STRIP_Y = 320, PALETTE_Y = 496, LONGEST = 96 };
static struct
{
    u8 text[LONGEST];
    short style, wide, large;
    long used;
} strips[STRIPS];
static struct { const u8 *text; short style; } asked[16]; /* by line */
static long now;
static MotionFile words; /* of the language: a line for each, what it says in Japanese and what goes in its place, after a tab */

static int Letter(const u8 **text);
static void ForgetText(void)
{
    int i;

    for (i = 0; i < STRIPS; i++)
        strips[i].used = -1;
}

/* A letter is of two bytes when the first one is of these: what the port writes is in capitals, whose accents are not */
static int IsWide(const u8 *text) { return text[1] != 0 && ((text[0] > 0x80 && text[0] < 0xA0) || text[0] >= 0xE0); }

/* What there is after that text, or the longest one that it starts with */
static const u8 *Find(const u8 *text, int whole, int *length)
{
    const u8 *line = words.data, *end = line + words.size, *best = 0;
    int i;

    for (*length = 0; line < end; line++)
    {
        for (i = 0; line + i < end && line[i] != '\t' && line[i] != '\n' && text[i] == line[i]; i++)
            ;
        if (line + i < end && line[i] == '\t' && i > *length && (!whole || text[i] == 0))
            best = line + i + 1, *length = i;
        while (line < end && *line != '\n')
            line++;
    }
    return best;
}

/* The text in the language: a sentence of the game, or several of its words with numbers between them. What somebody wrote stays */
static void Translate(const u8 *text, u8 *out)
{
    const u8 *from = text, *to;
    u8 *at = out;
    int length;

    if (words.data != 0 && (to = Find(text, 1, &length)) != 0)
    {
        for (; *to != '\n' && *to != 0 && at < out + LONGEST - 1; )
            *at++ = *to++;
        *at = 0;
        return;
    }
    while (words.data != 0 && *from != 0 && at < out + LONGEST - 40)
        if ((to = Find(from, 0, &length)) != 0)
        {
            while (*to != '\n' && at < out + LONGEST - 2)
                *at++ = *to++;
            from += length;
        }
        else if (*from < 0x80)
            *at++ = *from++;
        else if (from[0] == 0x82 && from[1] >= 0x4F && from[1] <= 0x58)
            *at++ = '0' + from[1] - 0x4F, from += 2;
        else if (from[0] == 0x81 && from[1] == 0x40)
            *at++ = ' ', from += 2;
        else if (from[0] == 0x81 && from[1] == 0x5E)
            *at++ = '/', from += 2;
        else
            break;
    *at = 0;
    if (*from != 0 || at == out)
    {
        for (length = 0; length < LONGEST - 2 && text[length] != 0; length++)
            out[length] = text[length];
        out[length] = 0;
    }
}

/* The title that a mission has when nobody gives it one is in Japanese, and is seen in the language: so it is for the keyboard too. Its letters are
 * those of two bytes that the keyboard has, without accents, and what somebody wrote is the same afterwards */
static void Typeable(const u8 *text, u8 *out, int letters)
{
    static const char plain[] = "AAAAAAACEEEEIIIIDNOOOOO*OUUUUY"; /* from 0xC0 on */
    u8 shown[LONGEST];
    const u8 *next = shown;
    int code;

    Translate(text, shown);
    for (; *next != 0 && letters > 0; letters--)
    {
        code = Letter(&next);
        if (code >= 0xC0 && code < 0xC0 + sizeof(plain) - 1)
            code = plain[code - 0xC0];
        if (code < 0x100 && (code = LetterOf(code)) == 0)
            code = 0x8140;
        *out++ = code >> 8;
        *out++ = code;
    }
    *out = 0;
}
void TrialShowTextEntry(short mode)
{
    u8 before[sizeof(TrialTextEntry)];

    if (mode == TRIAL_TEXT_TITLE && WalkLanguage != WALK_JAPANESE)
    {
        memcpy(before, TrialTextEntry, sizeof(before));
        before[sizeof(before) - 1] = 0;
        memset(TrialTextEntry, 0, sizeof(TrialTextEntry));
        Typeable(before, (u8 *)TrialTextEntry, sizeof(TrialTextEntry) / 2 - 1);
    }
    ShowTrialTextEntry(mode);
}

static int Letter(const u8 **text)
{
    int code = *(*text)++;

    if (!IsWide(*text - 1))
        return code;
    code = code << 8 | *(*text)++;
    if (WalkLanguage == WALK_JAPANESE)
        return code;
    /* those of two bytes that font.bin has */
    return code == 0x8140 ? ' ' : code >= 0x824F && code <= 0x8258 ? '0' + code - 0x824F : code >= 0x8260 && code <= 0x8279 ? 'A' + code - 0x8260
         : code >= 0x8281 && code <= 0x829A ? 'a' + code - 0x8281 : code == 0x8144 ? '.' : code == 0x8146 ? ':' : code == 0x8149 ? '!'
         : code == 0x8148 ? '?' : code == 0x815E ? '/' : code == 0x817C ? '-' : code == 0x8196 ? '*' : code;
}

/* The button of that letter, with the colour it has on the pad: a ring, dark inside, and the letter, in the shades from 8 on of Strip() */
static int DrawButton(int code, int letter, u8 line[WALK_GLYPH][STRIP / 2], int at)
{
    static unsigned short pixels[WALK_GLYPH * WALK_GLYPH];
    int wide = DrawGlyph(code, pixels), top = WALK_GLYPH, bottom = 0, left = WALK_GLYPH, right = 0, i, j;

    for (i = 0; i < WALK_GLYPH; i++)
        for (j = 0; j < wide; j++)
            if ((pixels[i * WALK_GLYPH + j] & 31) > 8)
            {
                top = i < top ? i : top, bottom = i > bottom ? i : bottom;
                left = j < left ? j : left, right = j > right ? j : right;
            }
    for (i = 0; i < WALK_GLYPH; i++)
        for (j = 0; j < WALK_GLYPH; j++)
        {
            int x = 2 * j - WALK_GLYPH + 1, y = 2 * i - WALK_GLYPH + 1, far = x * x + y * y, shade = 0;
            int from_x = j + (left + right + 1 - WALK_GLYPH) / 2, from_y = i + (top + bottom + 1 - WALK_GLYPH) / 2;

            if (far <= 23 * 23)
                shade = far > 18 * 18 ? letter == 'A' ? 8 : letter == 'B' ? 9 : letter == 'X' ? 10 : 11 : 12;
            if (shade == 12 && from_x >= 0 && from_x < wide && from_y >= 0 && from_y < WALK_GLYPH)
                shade += (pixels[from_y * WALK_GLYPH + from_x] & 31) / 11;
            if (shade > 14)
                shade = 14;
            line[i][(at + j) / 2] |= shade << (at + j) % 2 * 4;
        }
    return WALK_GLYPH + 4;
}

/* The strip that has that text, drawn now if there was none */
static int Strip(const u8 *text, int style)
{
    /* the colour of the letters, and their edge is black: those of TELOP.C */
    static const u8 colours[TRIAL_TELOP_STYLE_COUNT][3] = {{31, 31, 31}, {20, 20, 20}, {14, 20, 31}, {14, 28, 14}, {31, 10, 8}, {31, 28, 10}};
    /* A, B, X and Y, as BUTTONS of tools/languages.py; what is inside, and its letter */
    static const u16 buttons[] = {28 | 9 << 5 | 6 << 10 | 0x8000, 10 | 16 << 5 | 29 << 10 | 0x8000, 29 | 25 << 5 | 6 << 10 | 0x8000, 9 | 23 << 5 | 11 << 10 | 0x8000,
        5 | 5 << 5 | 5 << 10 | 0x8000, 18 | 18 << 5 | 18 << 10 | 0x8000, 0xFFFF};
    static unsigned short pixels[WALK_GLYPH * WALK_GLYPH];
    static u8 line[WALK_GLYPH][STRIP / 2];
    u8 shown[LONGEST];
    const u8 *next;
    int i, j, oldest = 0, at = 0, space = 0;
    RECT to;

    for (i = 0; i < STRIPS; i++)
    {
        if (strips[i].used >= 0 && strips[i].style == style && strcmp((char *)strips[i].text, (const char *)text) == 0)
            return i;
        if (strips[i].used < strips[oldest].used)
            oldest = i;
    }
    strips[oldest].style = style;
    strips[oldest].large = 0;
    for (i = 0; i < LONGEST - 1 && text[i] != 0; i++)
        strips[oldest].text[i] = text[i];
    strips[oldest].text[i] = 0;
    Translate(strips[oldest].text, shown);
    memset(line, 0, sizeof(line));
    for (next = shown; *next != 0; )
    {
        /* "A:" on its own is the button. The keyboard gives letters of two bytes, and then only the lines #.. are of the port */
        int ours = (*next < 0x80 || text[0] == '#') && (at == 0 || space), code = Letter(&next), wide, letter = code >= 0x8260 && code <= 0x8279 ? 'A' + code - 0x8260 : code;
        const u8 *after = next;

        space = code == ' ' || code == 0x8140;

        if (ours && (letter == 'A' || letter == 'B' || letter == 'X' || letter == 'Y') && at + WALK_GLYPH + 4 <= STRIP && ((i = Letter(&after)) == ':' || i == 0x8146))
        {
            at += DrawButton(code, letter, line, at);
            next = after + (*after == ' ');
            continue;
        }
        wide = DrawGlyph(code, pixels);

        if (at + wide > STRIP)
            break;
        strips[oldest].large |= code >= 0x100;
        for (i = 0; i < WALK_GLYPH; i++)
            for (j = 0; j < wide; j++)
            {
                int light = pixels[i * WALK_GLYPH + j] & 31, x = at + j;

                line[i][x / 2] |= (light == 0 ? 0 : 1 + light * 6 / 31) << x % 2 * 4;
            }
        at += wide;
    }
    strips[oldest].wide = at;
    setRECT(&to, STRIP_X + oldest / 7 * STRIP / 4, STRIP_Y + oldest % 7 * WALK_GLYPH, STRIP / 4, WALK_GLYPH);
    LoadImage(&to, (u_long *)line);
    for (i = 0; i < TRIAL_TELOP_STYLE_COUNT; i++)
    {
        u16 palette[16] = {0};

        for (j = 1; j < 8; j++)
            palette[j] = colours[i][0] * j / 7 | colours[i][1] * j / 7 << 5 | colours[i][2] * j / 7 << 10 | 0x8000;
        memcpy(palette + 8, buttons, sizeof(buttons));
        palette[15] = palette[7]; /* for the QR too */
        setRECT(&to, STRIP_X + 16 * i, PALETTE_Y, 16, 1);
        LoadImage(&to, (u_long *)palette);
    }
    DrawSync(0);
    return oldest;
}

/* What so many texels take on the screen: as TELOP_SIZE() of draw.c, and a bit wider on the screens of 512 points across */
static int Across(int strip, int texels) { return texels * (strips[strip].large ? 4 : 3) * (WalkWide ? 4 : 3) / 18; }

void TrialSetupColoredTelop(u8 *text, short line, TrialTelopStyle style)
{
    asked[line & 15].text = text;
    asked[line & 15].style = style;
}
void TrialSetupTelop(u8 *text, short line) { TrialSetupColoredTelop(text, line, TRIAL_TELOP_WHITE); }
static int StripOf(const u8 *text)
{
    int i, strip;

    for (i = 0; i < COUNT(asked) - 1 && asked[i].text != text; i++)
        ;
    strip = Strip(text, asked[i].text == text ? asked[i].style : TRIAL_TELOP_WHITE);
    strips[strip].used = ++now;
    return strip;
}
s32 TrialTelopWidth(u8 *text)
{
    int strip = StripOf(text);

    return Across(strip, strips[strip].wide);
}
void TrialDrawTelop(GsOT_TAG *org, s32 x, s32 y, u8 *text)
{
    int strip, at, high;
    POLY_FT4 poly;

    if (*text == 0)
        return;
    strip = StripOf(text);
    high = strips[strip].large ? WALK_GLYPH * 2 / 3 : WALK_GLYPH / 2;
    y += (TELOP_BITMAP_SIZE - high) / 2;
    for (at = 0; at < strips[strip].wide; at += 256) /* what a texture page is across */
    {
        int left = strips[strip].wide - at, wide = left > 255 ? 255 : left, v = (STRIP_Y & 255) + strip % 7 * WALK_GLYPH;
        int from = x + Across(strip, at), to = x + Across(strip, at + (left > 256 ? 256 : left));

        setPolyFT4(&poly);
        setRGB0(&poly, 128, 128, 128);
        setXY4(&poly, from, y, to, y, from, y + high, to, y + high);
        setUV4(&poly, 0, v, wide, v, 0, v + WALK_GLYPH, wide, v + WALK_GLYPH);
        poly.tpage = 1 << 4 | (STRIP_X + strip / 7 * STRIP / 4 + at / 4) / 64;
        poly.clut = PALETTE_Y << 6 | (STRIP_X + 16 * strips[strip].style) / 16;
        GsSortPoly(&poly, OTablePt, 0);
    }
}

/* What they do in a mission, for its pause: the place of the rows of menu.c is that of the numbers of its clock. x: its middle */
void TrialLegend(int row, const char *text, int x, int y)
{
    TrialSetupTelop((u8 *)text, row);
    TrialDrawTelop(OTablePt->org, x - TrialTelopWidth((u8 *)text) / 2, y, (u8 *)text);
}

/* What the buttons do on that part of the editor, next to its commands: the lines #<mode><number> */
static void ShowLegend(void)
{
    static u8 names[5][4];
    int i, length;

    for (i = 0; i < COUNT(names) && words.data != 0; i++)
    {
        sprintf((char *)names[i], "#%d%d", TrialEditorMode, i);
        if (Find(names[i], 1, &length) == 0)
            continue;
        TrialSetupColoredTelop(names[i], 8 + i, TRIAL_TELOP_YELLOW);
        TrialDrawTelop(OTablePt->org, -40, 6 + 15 * i, names[i]);
    }
}

/* The letters that there are in Japanese: the parts of each hundred of codes, the first and the last one */
static int IsLetter(int code)
{
    static const u16 parts[][2] = {{0x8140, 0x817E}, {0x8180, 0x81AC}, {0x81B8, 0x81BF}, {0x81C8, 0x81CE}, {0x81DA, 0x81E8}, {0x81F0, 0x81F7},
        {0x81FC, 0x81FC}, {0x824F, 0x8258}, {0x8260, 0x8279}, {0x8281, 0x829A}, {0x829F, 0x82F1}, {0x8340, 0x837E}, {0x8380, 0x8396},
        {0x839F, 0x83B6}, {0x83BF, 0x83D6}, {0x8440, 0x8460}, {0x8470, 0x847E}, {0x8480, 0x8491}, {0x849F, 0x84BE}, {0x889F, 0x88FC}, {0x9840, 0x9872}};
    int i, trail = code & 0xFF;

    for (i = 0; i < COUNT(parts); i++)
        if (code >= parts[i][0] && code <= parts[i][1])
            return 1;
    return code >= 0x8940 && code < 0x9800 && trail >= 0x40 && trail != 0x7F && trail <= 0xFC;
}
u16 *TrialGlyphAt(int code)
{
    static u16 blank[1], letter[1];

    return IsLetter(code) && code != TRIAL_SJIS_SPACE ? letter : blank; /* only whether they are the same is looked at */
}
/* The keyboard: letters of 16 by 15 over paper, dark and with a softer edge, as those of UploadTrialGlyph.c, from those of 24 */
short UploadTrialGlyph(u16 code, RECT *area)
{
    static u16 large[WALK_GLYPH * WALK_GLYPH];
    u16 pixels[16][16];
    int x, y, i;

    ForgetText(); /* it shares its place */
    if (!IsLetter(code))
        return 0;
    memset(pixels, 0, sizeof(pixels));
    if (code != TRIAL_SJIS_SPACE)
        DrawGlyph(code, large);
    for (y = 0; y < 15 && code != TRIAL_SJIS_SPACE; y++)
        for (x = 0; x < 16; x++)
        {
            int ink = 0;

            for (i = 0; i < 4; i++)
                ink += large[(y * 24 / 15 + i / 2) * WALK_GLYPH + x * 3 / 2 + i % 2] != 0;
            pixels[y][x] = ink > 1 ? TRIAL_GLYPH_INK : ink ? TRIAL_GLYPH_EDGE : 0;
        }
    LoadImage(area, (u_long *)pixels);
    DrawSync(0);
    return 1;
}

/* A square of the map on the screens of the editor: its polygons as they are seen now */
void TrialDrawTile(ModelType *model)
{
    const TmdObjectRecord *object = (TmdObjectRecord *)model->object.tmd;
    MATRIX matrix;

    if (model->attribute & MODEL_ATTR_HIDDEN)
        return;
    GsGetLs(&model->locate, &matrix);
    GsSetLsMatrix(&matrix);
    DrawQuads((const SVECTOR *)object->linked.vertices, (const TMD_P_TNG4 *)object->linked.primitives, object->linked.primitive_count);
}

/* The missions in the VMU, made smaller: a byte up to 127 and that many and one more as they are; or from 128 on, how many of those already
 * written are repeated, from 3, and in two bytes how far back they are. Most of a mission are empty squares and patrols */
enum { SHORTEST = 3, LARGEST = 127 + SHORTEST };
int TrialPack(const u8 *in, int size, u8 *out)
{
    int at = 0, to = 0, alone = -1;

    while (at < size)
    {
        int best = 0, where = 0, from;

        for (from = at - 1; from >= 0 && best < LARGEST; from--)
        {
            int same = 0;

            while (same < LARGEST && at + same < size && in[from + same] == in[at + same])
                same++;
            if (same > best)
                best = same, where = at - from;
        }
        if (best > SHORTEST)
        {
            out[to++] = 0x80 | best - SHORTEST;
            out[to++] = where;
            out[to++] = where >> 8;
            at += best;
            alone = -1;
            continue;
        }
        if (alone < 0 || out[alone] == 127)
            alone = to, out[to++] = 0;
        else
            out[alone]++;
        out[to++] = in[at++];
    }
    return to;
}
/* It can come from anybody: returns 0 only if it is as large as it has to be, without looking out of either */
int TrialUnpack(const u8 *in, int length, u8 *out, int size)
{
    int at = 0, to = 0;

    while (at < length)
    {
        int code = in[at++], count = code & 0x7F;

        if (code < 0x80)
        {
            if (++count > length - at || count > size - to)
                return -1;
            memcpy(out + to, in + at, count);
            at += count;
            to += count;
        }
        else
        {
            int back;

            if (length - at < 2 || (count += SHORTEST) > size - to)
                return -1;
            back = in[at] | in[at + 1] << 8;
            at += 2;
            if (back == 0 || back > to)
                return -1;
            for (; count > 0; count--, to++)
                out[to] = out[to - back];
        }
    }
    return to == size ? 0 : -1;
}

static u32 ChecksumOf(const TrialMissionData *mission)
{
    const u8 *bytes = (const u8 *)mission;
    u32 parts[3] = {0, 0, 0}, sum;
    int i;

    for (i = 0; i < TRIAL_MISSION_METADATA_SIZE; i++)
        parts[0] += bytes[4 + i];
    for (i = 0; i < TRIAL_MISSION_MAP_SIZE; i++)
        parts[1] += bytes[TRIAL_MISSION_HEADER_SIZE + i];
    for (i = 0; i < TRIAL_MISSION_LAYOUT_SIZE; i++)
        parts[2] += bytes[TRIAL_MISSION_HEADER_SIZE + TRIAL_MISSION_MAP_SIZE + i];
    sum = parts[0] * TRIAL_MISSION_MAP_SIZE + parts[2] * 64 + parts[1] & TRIAL_MISSION_CHECKSUM_MASK;
    if (sum == 0)
        sum = 1;
    return mission->header.checksum & TRIAL_MISSION_PRESERVED_CHECKSUM_BIT | sum;
}
u32 CalculateTrialMissionChecksum(void) { return ChecksumOf(&TrialMission); }

/* That the game can use a mission, whoever made it. What depends on the squares of its theme, ValidateTrialEditorMap() */
static int Ends(const char *text, int size)
{
    while (size-- > 0)
        if (*text++ == 0)
            return 1;
    return 0;
}
int TrialCheck(const TrialMissionData *mission)
{
    const TrialMissionHeader *header = &mission->header;
    int i, j, players = 0;

    if ((header->flags & TRIAL_OBJECTIVE_MASK) > TRIAL_FIND_HERB || header->theme < 0 || header->theme >= TRIAL_THEME_COUNT ||
        !Ends(header->title, sizeof(header->title)) || !Ends(header->author, sizeof(header->author)) || !Ends(header->password, sizeof(header->password)))
        return -1;
    for (i = 0; i < TRIAL_MISSION_RECORD_COUNT; i++)
        if (header->records[i].time >= 0 && !Ends(header->records[i].name.text, sizeof(header->records[i].name.text)))
            return -1;
    for (i = 0; i < TRIAL_PLACEMENT_COUNT; i++)
    {
        const TrialPlacement *placed = &mission->placements[i];
        const character_kind *kind;

        if (placed->kind == CHARACTER_KIND_END)
            continue;
        players += placed->kind == 0;
        kind = (const character_kind *)At(((u32 *)At(APPEARANCES))[header->theme + 1]);
        while (*kind != CHARACTER_KIND_END && *kind != placed->kind)
            kind++;
        if ((*kind == CHARACTER_KIND_END && placed->kind != 0 && placed->kind != TONO && placed->kind != HIME && placed->kind != TRIAL_HERB_OBJECT) ||
            placed->x < 0 || placed->x >= TRIAL_MAP_WIDTH || placed->z < 0 || placed->z >= TRIAL_MAP_HEIGHT || placed->route_last < 0 ||
            placed->route_last >= TRIAL_PATROL_CAPACITY)
            return -1;
        for (j = 0; j <= placed->route_last && placed->route_last > 0; j++)
            if (placed->route[j].x < 0 || placed->route[j].x >= TRIAL_MAP_WIDTH || placed->route[j].z < 0 || placed->route[j].z >= TRIAL_MAP_HEIGHT ||
                (placed->route[j].wait != 0 && ((u16)placed->route[j].facing > 3 || (u16)placed->route[j].wait > 9)))
                return -1;
    }
    return players == 1 && mission->placements[0].kind == 0 ? 0 : -1;
}

/* The card. The game goes on being the one that asks, tells and tries again (UpdateTrialCard...c); here is only what it had in MEMCARD.C.
 * Its files are M and the checksum of the mission, here after a T, and "TENCHU" is that of the port, with the records of its own missions */
static u32 vmus; /* those that there were the last time */
static WalkCardList listed;
static int listed_count;

static int Work(int operation, void *data, int size)
{
    int result = MenuCard(operation, data, size);

    while (result == WALK_CARD_BUSY)
        result = MenuCard(WALK_CARD_WAIT, 0, 0);
    return result;
}
static card_result Result(int result)
{
    return result == WALK_CARD_DONE ? CARD_RESULT_SUCCESS : result == WALK_CARD_NONE ? CARD_RESULT_NO_CARD
         : result == WALK_CARD_EMPTY ? CARD_RESULT_FILE_NOT_FOUND : result == WALK_CARD_FULL ? CARD_RESULT_FULL : CARD_RESULT_DAMAGED;
}
static int IsGame(const u8 *name) { return strcmp((const char *)name, TrialCardGamePath) == 0; }

card_result ChkCard(void) { return MenuCard(WALK_CARD_PRESENT, 0, 0) == 0 ? CARD_RESULT_NO_CARD : CARD_RESULT_SUCCESS; }
card_result CheckTrialCard(void)
{
    u32 before = vmus;

    vmus = MenuCard(WALK_CARD_PRESENT, 0, 0);
    return vmus == 0 ? CARD_RESULT_NO_CARD : vmus != before ? CARD_RESULT_NEW_CARD : CARD_RESULT_SUCCESS;
}
s16 GetTrialCardDirectory(char *pattern)
{
    int i, count = 0;
    card_result result;

    if (IsGame((u8 *)pattern))
        return 0;
    result = Result(Work(WALK_CARD_LIST, &listed, sizeof(listed)));
    if (result != CARD_RESULT_SUCCESS)
        return -result;
    for (i = 0; i < listed.count && count < TRIAL_CARD_DIRECTORY_CAPACITY; i++)
        if (pattern[1] == '*' || strcmp(listed.names[i] + 1, pattern) == 0)
            strcpy(TrialCardDirectory[count++].name, listed.names[i] + 1);
    return listed_count = count;
}
enum card_result MemCardGetDirentry(enum memcard_channel channel, char *pattern, DIRENTRY *out, s32 *count, s32 from, s32 most)
{
    *count = 0;
    return ChkCard(); /* each file says when there is no room for it */
}
static WalkCardFile file;
static u8 packed[sizeof(TrialMissionData) + sizeof(TrialMissionData) / 128 + 1];
static void NameFile(const u8 *name) { sprintf(file.name, "T%.8s", name); file.bytes = packed; }

card_result LoadTrialCard(s32 target, u8 *name, void *header, s32 size)
{
    static TrialMissionData read;
    int result;

    NameFile(name);
    file.size = sizeof(packed);
    result = Work(WALK_CARD_READ, &file, sizeof(file));
    if (result != WALK_CARD_DONE)
        return Result(result);
    if (TrialUnpack(packed, file.size, (u8 *)&read, sizeof(read)) < 0 || TrialCheck(&read) < 0)
    {
        if (header != 0) /* it is not in the list, which goes from the last one to the first: the ones that are already there, down */
        {
            memmove(header, (TrialMissionHeader *)header + 1, (listed_count - 1 - TrialCardDirectoryCursor) * sizeof(TrialMissionHeader));
            memset((TrialMissionHeader *)header + (listed_count - 1 - TrialCardDirectoryCursor), 0, sizeof(TrialMissionHeader));
            return CARD_RESULT_SUCCESS;
        }
        memset(&read, 0, sizeof(read)); /* so that it is told that it is not right */
    }
    if (header != 0)
        memcpy(header, &read, sizeof(TrialMissionHeader));
    else
        TrialMission = read;
    return CARD_RESULT_SUCCESS;
}
card_result SaveCard(s32 target, u8 *name, void *data, s32 size, s16 overwrite)
{
    int i;

    if (IsGame(name))
        return Result(MenuSave());
    NameFile(name);
    if (!overwrite)
    {
        i = Work(WALK_CARD_LIST, &listed, sizeof(listed));
        if (i != WALK_CARD_DONE)
            return Result(i);
        for (i = 0; i < listed.count; i++)
            if (strcmp(listed.names[i], file.name) == 0)
                return CARD_RESULT_FILE_EXISTS;
    }
    /* its name in the console's list of files: only what it has of letters of one byte */
    {
        const u8 *from = ((TrialMissionData *)data)->header.title;
        int saved = WalkLanguage;

        WalkLanguage = WALK_ENGLISH;
        for (i = 0; *from != 0 && i < sizeof(file.title) - 1; i++)
        {
            int code = Letter(&from);

            file.title[i] = code < 0x80 ? code : '?';
        }
        file.title[i] = 0;
        WalkLanguage = saved;
    }
    file.size = TrialPack(data, size, packed);
    return Result(Work(WALK_CARD_WRITE, &file, sizeof(file)));
}
card_result DeleteCard(u8 *name)
{
    NameFile(name);
    return Result(Work(WALK_CARD_DELETE, &file, sizeof(file)));
}
card_result FormatCard(void) { return CARD_RESULT_DAMAGED; } /* the console does it */
/* There is no icon, but this is the last thing of that screen, which then left empty the place of the buttons that the editor asks with */
void PrepareTrialCardIcon(TCardHeader *header, s16 operation)
{
    if (operation != TRIAL_CARD_ICON_RELEASE)
        return;
    LoadTIMAndFree(TrialFileRead("K:\\MBUTTONJ.TIM"));
    ForgetText(); /* the end of the long ones is there too */
}
/* The VMU is as wide on the screens with more points across; the buttons of there are already right */
void TrialSortCard(GsSPRITE *sprite, GsOT *ot, u16 priority)
{
    if (sprite == &McardSprite->sprite)
        sprite->scalex = FIXED_ONE * (WalkWide ? WalkWide : 320) / 320;
    GsSortSprite(sprite, ot, priority);
}

/* The mission as QR codes, from the screen where it is seen before playing it. A telephone opens index.html with what is after the #, that no
 * server sees: "1/3/<check>/<data>". The check is the same in all of those of a mission, and the data is that of the file of the VMU, 5 bits a
 * letter: 0-9 A-V. The codes that somebody kept stop working if that address changes */
#define SHARE_URL "https://bowie182.github.io/tenchudreamcast/#"
enum { SHARE_X = 896, SHARE_Y = 320, SHARE_EDGE = 4 /* modules, white */ };
static int Codes(int size, int bytes)
{
    int most = QrBits(size, 0, QrLetters(size)), each = QrLetters(size);

    while (QrBits(size, sizeof(SHARE_URL) - 1, each) > most)
        each--;
    each -= 15; /* "99/99/FFFFFFFF/" */

    return ((bytes * 8 + 4) / 5 + each - 1) / each;
}
static int ShareCode(int size, int part, int bytes, u8 *modules)
{
    static char text[1280];
    int parts = Codes(size, bytes), letters = (bytes * 8 + 4) / 5, i, at;
    u32 check = 2166136261u;

    for (i = 0; i < bytes; i++)
        check = (check ^ packed[i]) * 16777619;
    at = sprintf(text, SHARE_URL "%d/%d/%08X/", part + 1, parts, check);
    for (i = letters * part / parts; i < letters * (part + 1) / parts; i++)
    {
        int bit = i * 5, two = packed[bit / 8] << 8 | (bit / 8 + 1 < bytes ? packed[bit / 8 + 1] : 0);

        text[at++] = "0123456789ABCDEFGHIJKLMNOPQRSTUV"[two >> (11 - bit % 8) & 31];
    }
    text[at] = 0;
    return QrMake(size, text, modules);
}
/* The code, white over black, as a texture of a point for each module, in the place of half of the strips of text. Returns its points across */
static int LoadCode(int size, int part, int bytes)
{
    static u8 modules[QR_MOST * QR_MOST], line[QR_MOST + 2 * SHARE_EDGE][(QR_MOST + 2 * SHARE_EDGE + 3) / 4 * 2];
    int across = ShareCode(size, part, bytes, modules), all = across + 2 * SHARE_EDGE, x, y, i;
    RECT to;

    memset(line, 0, sizeof(line));
    for (y = 0; y < all; y++)
        for (x = 0; x < all; x++)
        {
            int in_x = x - SHARE_EDGE, in_y = y - SHARE_EDGE;

            if (in_x < 0 || in_y < 0 || in_x >= across || in_y >= across || !modules[in_y * across + in_x])
                line[y][x / 2] |= 15 << x % 2 * 4;
        }
    setRECT(&to, SHARE_X, SHARE_Y, sizeof(line[0]) / 2, all);
    LoadImage(&to, (u_long *)line);
    DrawSync(0);
    ForgetText();
    for (i = STRIPS / 2; i < STRIPS; i++)
    {
        strips[i].text[0] = 0;
        strips[i].used = 0x7FFFFFFF;
    }
    return all;
}
static void Share(void)
{
    static const u8 *says[] = {(u8 *)"#90", (u8 *)"#91", (u8 *)"#92"};
    static const int units[QR_SIZES] = {4, 3, 2}; /* of 320 x 240: twice as many points on the screen */
    static int size = 1;
    int bytes = TrialPack((u8 *)&TrialMission, sizeof(TrialMission), packed), part = 0, all = 0, i;
    u_long held = GetRealPad(0), pressed = 0;
    char number[12];
    POLY_FT4 poly;

    do
    {
        int parts = Codes(size, bytes), wide;

        if (pressed & (PADRright | PADLright | PADR1))
            part = (part + 1) % parts, all = 0;
        else if (pressed & (PADLleft | PADL1))
            part = (part + parts - 1) % parts, all = 0;
        else if (pressed & PADRleft)
            size = (size + 1) % QR_SIZES, parts = Codes(size, bytes), part = 0, all = 0;
        if (all == 0)
            all = LoadCode(size, part, bytes);
        wide = all * units[size];
        StartDrawing();
        setPolyFT4(&poly);
        setRGB0(&poly, 128, 128, 128);
        setXY4(&poly, 146 - wide, -wide / 2, 146, -wide / 2, 146 - wide, wide - wide / 2, 146, wide - wide / 2);
        setUV4(&poly, 0, SHARE_Y & 255, all, SHARE_Y & 255, 0, (SHARE_Y & 255) + all, all, (SHARE_Y & 255) + all);
        poly.tpage = 1 << 4 | SHARE_X / 64;
        poly.clut = PALETTE_Y << 6 | (STRIP_X + 16 * TRIAL_TELOP_WHITE) / 16;
        GsSortPoly(&poly, OTablePt, 10);
        sprintf(number, "%d/%d", part + 1, parts);
        TrialSetupColoredTelop((u8 *)number, 0, TRIAL_TELOP_YELLOW);
        TrialDrawTelop(OTablePt->org, -146, -40, (u8 *)number);
        for (i = 0; i < COUNT(says); i++)
        {
            TrialSetupTelop((u8 *)says[i], 1 + i);
            TrialDrawTelop(OTablePt->org, -146, -10 + 18 * i, (u8 *)says[i]);
        }
        SkipFrame = 2;
        EndDrawing(-2);
        i = GetRealPad(0);
        pressed = i & ~held;
        held = i;
    } while (!(pressed & (PADRdown | PADRup)));
    ForgetText();
}
/* Its button is after those of that screen, as another one of them: see share_image() of tools/editor.py, that has the same 34 */
static GsSPRITE share_button;
void TrialLoadConfirmation(void)
{
    u_long *data = TrialFileRead("K:\\QR.TIM");
    GsIMAGE image;
    Sprite3D *sprite;

    LoadTrialConfirmationGraphics();
    GetTIMInfo(data, &image);
    LoadTIMAndFree(data);
    sprite = SetupSprite(0, &image);
    share_button = sprite->sprite;
    vfree(sprite);
    share_button.x = 34 + share_button.w / 2;
    share_button.y = TrialConfirmationSprites[TRIAL_CONFIRM_CONTROLS]->sprite.y;
}
/* Y shares it. What that screen was drawing goes on after it */
u_long TrialConfirmPad(short port, u_long *held, short still)
{
    u_long pressed = ReadTrialMenuPad(port, held, still);

    if (pressed == PADRup)
    {
        CdaStop();
        EndDrawing(-2);
        Share();
        *held = GetRealPad(port);
        StartDrawing();
        return 0;
    }
    GsSortSprite(&share_button, OTablePt, 10);
    return pressed;
}

/* As main() of TRIAL.EXE */
void RunTrial(void)
{
    static const u32 all = (1 << TRIAL_PRESET_COUNT) - 1;
    static int language = -1;
    int i, stage = StageID;

    if (tables.data == 0)
    {
        tables = ReadFile("trial.dat");
        if (tables.size != 0xD000)
            SystemOut((unsigned char *)"BAD TRIAL.DAT");
        for (i = 0; i < COUNT(imports); i++)
            memcpy(imports[i].to, At(imports[i].address), imports[i].size);
    }
    if (language != WalkLanguage)
    {
        free(words.data);
        words = ReadFile("menu/trial.txt");
        language = WalkLanguage;
    }
    ForgetText();
    WalkTrialClear();
    ShowStage(0, 0, 0); /* there is no room for both, nor would the other one find its textures */
    WalkTrial = WalkMenu = 1;
    WalkWide = 0;
    StageID = 0; /* whose files are the ones for all */
    vmus = 0;
    TRIAL_STATE->mission_flags |= all; /* all of them open, as those of the game */
    memset(&TrialMission, 0, sizeof(TrialMission));
    RunMissionEditor();
    TrialFadeSprite = 0; /* it is freed at the end, where the PS1 went on to load another program */
    CdaStop();
    WalkTrialClear();
    ShowStage(0, 0, 0);
    WalkTrial = 0;
    WalkMenu = 1;
    WalkWide = 0;
    StageID = stage;
    if (WalkTables(0) < 0)
        SystemOut((unsigned char *)"BAD TABLES");
}
