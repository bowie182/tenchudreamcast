/* What the character code of the game needs from the rest of it. */
#define HumanData HumanDataOfMain /* 78 there and 12, and here room for one more of each, for the editor */
#define StageAppearance StageAppearanceOfMain
#include "main.exe.h"
#undef HumanData
#undef StageAppearance
#include "action.h"
#include "afterimage.h"
#include "appear.h"
#include "chranim.h"
#include "conflict.h"
#include "effect.h"
#include "filesystem.h"
#include "humanoid.h"
#include "images.h"
#include "infoview.h"
#include "item.h"
#include "layout_save.h"
#include "misc.h"
#include "model.h"
#include "padcmd.h"
#include "score.h"
#include "sound.h"
#include <stage.h> /* of the game */
#include "think.h"
#include "tmdfast.h"
#include "tuning.h"
#include "vmemory.h"

#include "walk.h"

extern void *malloc(size_t size);
extern void *realloc(void *memory, size_t size);

static WalkSystem host;

#define COUNT(array) (sizeof(array) / sizeof((array)[0]))
#define FAR_AWAY 18000 /* more than what is drawn of the stage */

/* Globals of MAIN.EXE that start at zero */
AreaMapType *GlobalAreaMap, *BalmaAreaMap;
AreaNodeType *FieldArea;
NodeIndexType *FieldIndex;
MapAttribute FieldAttrib;
MapVector map;
long AreaMapLastY;
s16 ConflictObjects;
SVECTOR ConflictDistance;
ModelType *ConflictModel;
ModelType World;
Humanoid *Me_MOTION_C, *StagePlayer, *HumanGroup[MAX_HUMANS], *DeadHumanoid;
Humanoid *VISIBLE_CHARACTERS_ON_STAGE_[MAX_HUMANS];
s16 VISIBLE_ENEMIES_, DrawModeSave[MAX_HUMANS], ThinkBudget, ThinkBudgetRaw, ThinkCount;
short Humans, Criticals, Murders, FriendHits, Findenemies, StageEnemies, StageCitizens, NowStage, SkipFrame, dtPAD;
motion_id motID;
motion_move_mode motMODE;
MotionManager *dtM;
VECTOR *dtL;
SVECTOR *dtR, *dtV;
pad_command dtCMD;
short MotionUpdateMode;
HumanAnimType CVAhuman[N_CVA_HUMANS];
action_halt_state ActionHalt;
item_selection SelectedItem = ITEM_NONE;
short ItemCursor = ITEM_SHURIKEN;
long GameClock;
u32 PacketUsed;
TSystemFlag SystemFlag;
tmd_renderer_bank DrawTMDmode;
stage_id StageID;
TEnemyLayout enemy[MAX_ENEMIES];
TPadPort PadPort[2][4];
PadArrangeType PadArrange;
control_scheme ControlScheme;
Humanoid *NINKEN_CHARACTER_PTR;
TItem items[MAX_ITEMS];
HenshinModelSnapshot Item_save, HenshinSnapshot;
ModelType *SyurikenModel, *ArrowModel, *NingyoModel, *HappouModel, *ShadowMdl, *BLOOD_POOL_MODEL_, *ModelHook;
Sprite3D *sprNapalm, *sprNapalm2, *sprSmoke[N_SMOKE_SPRITES], *sprBomb[N_EXPLOSION_SPRITES];
Sprite3D *SpriteSnow[N_SNOW_SPRITES], *ItemImage[N_ITEM_SLOTS];
GsSPRITE TargetSprite[1], SpriteGoshikimai, sprBlood[N_BLOOD_SPRITES], sprBloodStay[N_BLOOD_SPRITES];
GsSPRITE sprFrame[MaxFrames], sprSplash, sprImpact[MaxImpacts];
GsSPRITE CursorImage, NumberImage, KehaiImage[N_KEHAI_IMAGES], MapImage;
GsIMAGE *AfterIMG;
POLY_F4 plyBleed;
TEffectSlot EffectSlot[N_EFFECT_SLOTS], dmy;
int EFFECT_CURSOR_;
s16 TexScrollX, TexScrollY;
LifeBarEntry LifeBar[nLifeBar];
u8 fInitialize, PutMapMode;
u16 StrainPhase;
s16 ARMOUR_EQUIPPED_, CARRY_30_ITEMS_CHEAT_APPLIED;
s32 PlayerSSR, ProbeLevelLow, ProbeLevelHigh;
u16 ProbeAttrib[2];
s32 StickonItem;
SoundEffect *StageSE;
s16 voice;
short VoiceMode;
SVECTOR UnitVector;
VECTOR UnitVector2, cv;
TCameraStatus CamState;
GsRVIEW2 ViewInfo;
s32 Projection;
u16 DEBUG_PAD_HELD_, DEBUG_PAD_PRESS_;
s16 DEBUG_CAMERA_INDEX_;
TCameraPos *DEBUG_CAMERA_BASE_ = &CamPos;
SVECTOR *DEBUG_CAMERA_SLOTS_[N_DEBUG_CAMERA_SLOTS];
char *DEBUG_CAMERA_LABELS_[N_DEBUG_CAMERA_SLOTS];

short StageBosses;
s32 StageTime;
EventSeqType *StageEvent, *Event[N_STAGE_EVENT_SLOTS];
Humanoid *eTarget[N_STAGE_EVENT_SLOTS], *CameraTarget;
ScoreResult STAGE_SCORE_COMPONENTS;
CVAType *CVAdata, *CVAnow;
short CVAtime, CVAflag, CameraSpeed;
camera_pan_mode CameraPanMode;
POLY_F4 TelopbgP;
u8 TelopText[64];
TCdaStatus CdaStatus; /* never busy, but in MenuBriefing() */
TMisc misc[MaxMisc];
u8 Misc_fInitial;
char tenchu_state[TENCHU_PERSISTENT_STATE_SIZE] __attribute__((aligned(4)));

/* And those with data, which WalkInit() copies */
TStageConfig StageConfig[N_STAGE_CONFIGS];
packed_stage_id StageOrder[N_STAGE_UIDS];
item_selection StageItem[N_STAGE_CONFIGS];
ShopItemDefault SHOP_ITEM_DEFAULTS[N_SHOP_ITEMS];
char *ITEM_SELECTION_SCREEN_PATHS[N_LANGUAGES], *ITEM_HELP_ARCHIVE_PATHS[N_LANGUAGES];
char *STAGE_RESULT_BACKGROUND_PATHS[N_LANGUAGES], *STAGE_RESULT_RANK_ARCHIVE_PATHS[N_LANGUAGES];
char *GAME_OVER_FADE_PREFIXES[N_LANGUAGES], *GAME_OVER_ARCHIVE_PATHS[N_LANGUAGES];
char NUMBER_TIM_PATH[32], fmt_arc[12], path_demo[24], path_demo_start_fadeio_tim[40];
SVECTOR HermiteTable[N_SPLINE_BASIS_ROWS];
MotionRegistType MOTcommon[41];
HumanDataType HumanData[80];
u8 ButtonAssign[N_BUTTON_ASSIGNMENTS];
WeaponModelType WeaponModel[48];
WeaponType WeaponDB[31];
BattleType BattleDB[105];
struct BowTimingEntry BowTiming[N_BOW_TIMING_WINDOWS];
PadCommandSequence *Command[N_PAD_COMMAND_TABLE_ENTRIES];
void *DeadEvents[N_STEALTH_DEATH_MOTIONS];
character_kind *StageAppearance[N_STAGE_APPEARANCE_TABLES + 1];
StageCharType StageChar[24];
s16 direction[N_MAP_PROBE_DIRECTIONS][2];
short RefrectMove[N_MAP_PROBE_MASKS][2];
facing_angle RefrectVector[N_MAP_PROBE_MASKS];
TMakeDifInfo ref, pnt;
SVECTOR WallProbeL, WallProbeR, CamVecL[1], CamVecR[1];
TCameraPos CamPos, CamPosDefault, CamPosCriticalHit[N_CRITICAL_CAMERA_POSITIONS];
TCameraPos CamPosStickL, CamPosStickR, CamPosPeepL, CamPosPeepR, CamPosCrouch, CamPosRun;
VECTOR ItemTargetRay, vec_z_n20000, vec_y_n1200_z_400, vec_z_n100, vec_z_100, vec_z_n60, vec_y_n120_z_n240;
VECTOR vec_z_n120, vec_y_n120_z_n120, vec_z_n4096, vec_z_n1000, vec_z_n500;
short DropOffsets[8];
compact_character_kind HensinT[N_HENSHIN_STAGE_ROWS][N_PLAYABLE_CHARACTERS];
TLifeBarStyle LifeBarStyle[N_LIFE_BAR_STYLES];
s32 LifeBarParts[N_LIFE_BAR_STYLES][2];
DoorDataType DoorData[N_DOOR_TYPES];
PitfallDataType PitfallData[N_PITFALL_TYPES];
SpriteDataType SpriteData[N_MISC_SPRITE_TYPES];
MapPlacementType MapPlacement[N_STAGE_CONFIGS];
/* Those of briefing_screen_.c: its pictures, what is said, and when and how fast its text goes by, for each language */
struct
{
    char *background, *foreground;
    u16 narration_cue;
} BriefingAssets[N_LANGUAGES][N_STAGE_CONFIGS];
s16 BriefingLimit[N_LANGUAGES][N_STAGE_CONFIGS], StageScrollAdj[N_LANGUAGES][N_STAGE_CONFIGS];
TCameraPos CamPosSwim, CamPosKnockback, CamPosKnockbackAlt, CamPosHang;

/* Addresses from tenchu-decomp/config/symbols.main.exe.txt */
static const struct
{
    void *to;
    u32 address, size;
} imports[] = {
#define IMPORT(name, address) {(void *)&name, address, sizeof(name)}
    IMPORT(HermiteTable, 0x800868A4),
    IMPORT(MOTcommon, 0x80086B94),
    {HumanData, 0x80088A8C, 78 * sizeof(HumanDataType)},
    IMPORT(ButtonAssign, 0x80011210),
    IMPORT(WeaponModel, 0x8008986C),
    IMPORT(WeaponDB, 0x80089AAC),
    IMPORT(BattleDB, 0x800891DC),
    IMPORT(BowTiming, 0x80097714),
    IMPORT(Command, 0x8008686C),
    IMPORT(DeadEvents, 0x80086B0C),
    {StageAppearance, 0x8008F188, N_STAGE_APPEARANCE_TABLES * sizeof(character_kind *)},
    IMPORT(StageChar, 0x8008E6DC),
    IMPORT(RefrectVector, 0x80086774),
    IMPORT(RefrectMove, 0x80086794),
    IMPORT(direction, 0x800867D4),
    IMPORT(ref, 0x80089F10),
    IMPORT(pnt, 0x80089F20),
    IMPORT(WallProbeL, 0x800979F4),
    IMPORT(WallProbeR, 0x800979FC),
    IMPORT(CamVecL, 0x80097A28),
    IMPORT(CamVecR, 0x80097A30),
    IMPORT(CamPosStickL, 0x80011A64),
    IMPORT(CamPosStickR, 0x80011A84),
    IMPORT(CamPosPeepL, 0x80011AA4),
    IMPORT(CamPosPeepR, 0x80011AC4),
    IMPORT(CamPosCrouch, 0x80011AE4),
    IMPORT(CamPosRun, 0x80011B04),
    IMPORT(CamPosSwim, 0x80011B24),
    IMPORT(CamPosKnockback, 0x80011B44),
    IMPORT(CamPosKnockbackAlt, 0x80011B64),
    IMPORT(CamPosHang, 0x80011B84),
    IMPORT(CamPosDefault, 0x80011BC0),
    IMPORT(CamPosCriticalHit, 0x80089F50),
    IMPORT(ItemTargetRay, 0x800121F0),
    IMPORT(vec_z_n20000, 0x80012238),
    IMPORT(vec_y_n1200_z_400, 0x80012248),
    IMPORT(vec_z_n100, 0x80012258),
    IMPORT(vec_z_100, 0x80012268),
    IMPORT(vec_z_n60, 0x80012278),
    IMPORT(vec_y_n120_z_n240, 0x80012288),
    IMPORT(vec_z_n120, 0x80012298),
    IMPORT(vec_y_n120_z_n120, 0x800122A8),
    IMPORT(vec_z_n4096, 0x800122B8),
    IMPORT(vec_z_n1000, 0x800122C8),
    IMPORT(vec_z_n500, 0x800122D8),
    IMPORT(DropOffsets, 0x8008E404),
    IMPORT(HensinT, 0x8008E3EC),
    IMPORT(LifeBarStyle, 0x8008E414),
    IMPORT(LifeBarParts, 0x8008E4B4),
    IMPORT(DoorData, 0x8008E624),
    IMPORT(PitfallData, 0x8008E6A8),
    IMPORT(SpriteData, 0x8008E6CC),
    IMPORT(MapPlacement, 0x8008E50C),
    IMPORT(BriefingAssets, 0x8008EA90),
    IMPORT(StageConfig, 0x80011F18),
    IMPORT(StageOrder, 0x8008EA78),
    IMPORT(StageItem, 0x8008ED50),
    IMPORT(SHOP_ITEM_DEFAULTS, 0x8008EDFC),
    IMPORT(ITEM_SELECTION_SCREEN_PATHS, 0x8008EF28),
    IMPORT(ITEM_HELP_ARCHIVE_PATHS, 0x800138F8),
    IMPORT(STAGE_RESULT_BACKGROUND_PATHS, 0x8008EF38),
    IMPORT(STAGE_RESULT_RANK_ARCHIVE_PATHS, 0x8008EF48),
    IMPORT(GAME_OVER_FADE_PREFIXES, 0x8008EF78),
    IMPORT(GAME_OVER_ARCHIVE_PATHS, 0x8008EF88),
    IMPORT(NUMBER_TIM_PATH, 0x80013848),
    IMPORT(fmt_arc, 0x80013B24),
    IMPORT(path_demo, 0x800137A0),
    IMPORT(path_demo_start_fadeio_tim, 0x80013AFC),
};

/* What tools/extract.py takes from MAIN.EXE, one after another */
static const struct
{
    u32 address, size;
} slices[] = {{0x80011000, 0x3000}, {0x80086000, 0x12000}};

/* ConflictObject, after one more: the doors of MISC.C look at number -1 when what touched them has
 * just gone. WalkInit() makes it another door, which they ignore */
#define CONFLICT_SIZE 120
ConflictObjectType conflict_objects[1 + N_CONFLICT_OBJECTS];
typedef char check_conflict_size[sizeof(ConflictObjectType) == CONFLICT_SIZE ? 1 : -1];

/* CAMERA.C uses the fast memory through both its address and these names */
char scratchpad[TENCHU_SCRATCHPAD_SIZE] __attribute__((aligned(4)));
#define TEXT_(x) #x
#define TEXT(x) TEXT_(x)
#define INSIDE(of, name, offset) \
    __asm__(".globl " TEXT(__USER_LABEL_PREFIX__) name "\n.set " TEXT(__USER_LABEL_PREFIX__) name \
            ", " TEXT(__USER_LABEL_PREFIX__) of " + " offset)
#define IN_SCRATCHPAD(name, offset) INSIDE("scratchpad", name, offset)
__asm__(".globl " TEXT(__USER_LABEL_PREFIX__) "ConflictObject\n.set " TEXT(__USER_LABEL_PREFIX__) "ConflictObject, "
        TEXT(__USER_LABEL_PREFIX__) "conflict_objects + " TEXT(CONFLICT_SIZE));
IN_SCRATCHPAD("scratch_rot_1f800040", "0x40");
IN_SCRATCHPAD("scratch_trans_1f800094", "0x94");
IN_SCRATCHPAD("scratch_trans_z_1f80009c", "0x9c");
/* And parts of the TLinkInfo that the programs of the game leave to one another */
INSIDE("tenchu_state", "CHOSEN_CHARACTER", "0x4");
INSIDE("tenchu_state", "CHOSEN_STAGE", "0x5");
INSIDE("tenchu_state", "STAGE_LAYOUT_NUMBER", "0x6");
INSIDE("tenchu_state", "ARMOUR_USED", "0x1a");
INSIDE("tenchu_state", "GameRetry", "0x48");
INSIDE("tenchu_state", "gNannido", "0x58");
INSIDE("tenchu_state", "gSound", "0x59");
INSIDE("tenchu_state", "gSELevel", "0x5b");
INSIDE("tenchu_state", "gfMemory", "0x5c");
INSIDE("tenchu_state", "Anakon", "0x5d");
INSIDE("tenchu_state", "CHOSEN_LANGUAGE", "0x5e");

char path_human[] = "human/", path_human_weapon[] = "weapon/", fmt_mad[] = "%s%s.mad", fmt_tmd[] = "%s%s.mad";
char msg_no_area_data[] = "NO AREA DATA", msg_conflict_regist_failure[] = "TOO MANY CONFLICTS";
char msg_human_overflow[] = "HUMAN OVERFLOW", msg_illigal_character_type[] = "BAD CHARACTER";
char msg_no_trace_point[] = "NO TRACE POINT", msg_sound_setup_failure[] = "NO ROOM FOR THE SOUNDS";
char fmt_stage_cad[] = "scenes", *STAGE_ANIMATION_PREFICES[N_LANGUAGES];
char fmt_unknown_door_type[] = "BAD DOOR %d", fmt_unknown_pitfall_type[] = "BAD PITFALL %d";
char fmt_undefined_effect[] = "BAD EFFECT %d", msg_misc_not_initialized[] = "NO EFFECTS";
char msg_unknown_sprite_type[] = "BAD SPRITE";
u8 *MiscTimNames[7], path_image_2[1]; /* see DrawScroll() */
char path_anim_tanka_tpd[] = "poem"; /* see GetTIMpackInfo() */
u8 ctype_tab[256] = {['0'] = 4, 4, 4, 4, 4, 4, 4}; /* CTYPE_DIGIT_BIT; the poem goes up to 6 */
Sprite3D *TANKA_SPRITES_[N_TANKA_SPRITES];
/* Of the debug mode, never on */
char fmt_dbg_quad[1], fmt_dbg_counts[1], fmt_num_paren[1], fmt_num_bracket[1], str_newline_3[1];
char str_mark_l[1], str_mark_r[1], str_mark_alert[1], str_newline[1], fmt_camera_edit[1], fmt_owner_r[1];
char fmt_dbg_pos[1], fmt_dbg_word[1], fmt_dbg_pair[1], fmt_dbg_rot[1];

void __wrap_DrawConstruction(void) {}  /* the stage: main.c does */
/* Only on the screens: see WalkCharacter() */
short DrawModelArchive(ModelArchiveType *archive, long gap)
{
    MATRIX matrix;
    int i;

    for (i = 0; WalkMenu && i < archive->n; i++)
    {
        GsGetLs(&archive->object[i]->locate, &matrix);
        GsSetLsMatrix(&matrix);
        DrawPiece(archive->object[i]->object.tmd, ~(1 << i));
    }
    return 0;
}
/* The screens and the pause call it, and WalkStep() replaces what it reads */
void __wrap_PadProc(void) { PadPort[0][0].button = host.pad(); }
long __wrap_GetRealPad(int port) { return MenuChosen() ? 0 : host.pad(); }
int FntPrint(char *format, ...) { return 0; }

/* Of files without a header */
extern short ControlAllHumanoid(void);                        /* HUMAN.C */
extern void KillHumanoid(Humanoid *human);
extern void ActivateHumans(void); /* WORLD.C */
extern void draw_visible_characters_(void); /* HUMAN.C */
extern void Camera(void);         /* CAMERA.C */
extern void InitEffect(void);     /* EFFECT.C */
extern void DrawEffect(void);
extern void reset_effects_(void);
extern void initialise_default_player_cameras_(void);
extern void DisposeSE(SoundEffect *se); /* AUDIO.C */
extern void StageEndScreen(void), game_over_screen_(void);
extern short TrialControlAllHumanoid(void); /* HUMAN.C of the editor, see trial_game.h */

/* The linker sends here the calls to GetTargetDistance(): archers give it a null pointer, which on
 * the PS1 is memory */
extern long __real_GetTargetDistance(Humanoid *human, short *angle);

long __wrap_GetTargetDistance(Humanoid *human, short *angle)
{
    short ignored;

    return __real_GetTargetDistance(human, angle != 0 ? angle : &ignored);
}

#define STICK_ONE 256
static int stick_turn, stick_tilt;  /* right and down, -STICK_ONE to STICK_ONE */
static int stick_speed = STICK_ONE; /* of what the motion moves */
static int centre;     /* in this step the camera has to go behind the player, or behind the line to who is locked */
static int stick_used; /* the directions of the pad come from it */
static int steering;   /* and in this step it moves the player: see Translate() */
static int go_yaw, go_speed; /* then, where to, as Humanoid.rotate, and how fast, as stick_speed */
static short full_turn;             /* of the player, per step */
int WalkTank;
int WalkInvertCamera;
int WalkInvincible;

/* The motions whose speed follows the stick, the direction that keeps them, and how much they turn,
 * in halves of Humanoid.turn, as in MOTION.C */
typedef struct
{
    short motion;
    u16 held;
    short turn;
} StickMove;

enum { FASTER = 125 }; /* percent of what the PS1 goes on foot, crouching and swimming; not the dashes, the jumps nor the others */

static const StickMove *FindMove(int motion)
{
    static const StickMove moves[] = {
        {MOT_MOVE, PADLup, 2}, {MOT_MOVE_BACK, PADLdown, 2}, {MOT_CHASE, PADLup, 1}, {MOT_CHASE_BACK, PADLdown, 4},
        {MOT_SQUAT_WALK_F, PADLup, 0}, {MOT_SQUAT_WALK_B, PADLdown, 0},
        {MOT_SQUAT_WALK_R, PADLright, 0}, {MOT_SQUAT_WALK_L, PADLleft, 0},
    };
    int i;

    for (i = 0; i < COUNT(moves); i++)
        if (moves[i].motion == motion)
            return &moves[i];
    return 0;
}

/* The linker sends here the calls to MoveHumanoid() of the other files */
extern void __real_MoveHumanoid(Humanoid *human, short ordr, short side);

static character_kind character;
static int dash_lasts; /* steps for which dash_aside counts, while there is no dash; it starts some after the presses */
static Humanoid *locked; /* see Lock() */
static int engaged;        /* in this step it is MoveAround() that moves the player: */
static int move_x, move_z; /* this much */
static int face_yaw;       /* looking there */
static int orbit;          /* how far it goes around; 0 before it starts */
static int turning;        /* on the spot, after who is locked: 1 to the right, -1 to the left */
static int pivoting;       /* and in the last step the game was given a side for it */
enum { QUIET = 2 }; /* a step of the motions of FindMove() with no sound */
static int dash_yaw;   /* where the last one goes, as Humanoid.rotate, when it starts */
static int dash_aside; /* and then from where the player looks, who turns along the walls; -1 until it starts */

/* Between -ANGLE_HALF and ANGLE_HALF */
static int Fold(int angle) { return (angle + ANGLE_HALF & ANGLE_FULL - 1) - ANGLE_HALF; }

static int Dashing(int motion)
{
    return (motion >= MOT_MOVE_DASH_FWD && motion <= MOT_MOVE_DASH_LEFT) ||
           (motion >= MOT_CHASE_DASH_BACK && motion <= MOT_CHASE_DASH_FWD) ||
           (motion >= MOT_SQUAT_ROLL_F && motion <= MOT_SQUAT_ROLL_L);
}

/* The motions of somebody on foot that does nothing else: standing, turning, running and stepping back */
static int OnFoot(int mid)
{
    return mid == MOT_NORMAL || mid == MOT_ENGAGE_STANCE || mid == MOT_MOVE || mid == MOT_MOVE_BACK || mid == MOT_CHASE ||
           mid == MOT_CHASE_BACK || mid == MOT_ENGAGE_TURN_R || mid == MOT_ENGAGE_TURN_L ||
           mid == MOT_NORMAL_TURN_R || mid == MOT_NORMAL_TURN_L;
}

/* a * b, or the inverse of a turn, a, times b */
static void Times(const MATRIX *a, const MATRIX *b, MATRIX *out, int inverse)
{
    int i, j, k;

    for (i = 0; i < 3; i++)
        for (j = 0; j < 3; j++)
        {
            int sum = 0;

            for (k = 0; k < 3; k++)
                sum += (inverse ? a->m[k][i] : a->m[i][k]) * b->m[k][j];
            out->m[i][j] = sum / FIXED_ONE;
        }
}

/* The legs in the models of the two characters, and how much farther they go crouching: a quarter, about the middle */
enum { THIGH_R = 7, THIGH_L = 10, ARM_R = 3 };
/* Turns a piece from outside, about the axes of the one that it hangs from */
static void Turned(ModelType *part, int x, int y, int z)
{
    SVECTOR angles = {x, y, z};
    MATRIX by, out;

    RotMatrixYXZ(&angles, &by);
    Times(&by, &part->locate.coord, &out, 0);
    memcpy(part->locate.coord.m, out.m, sizeof(out.m));
}

static int Stride(const MotionDataType *motion, int part, int angle)
{
    const MotionElementType *key = motion->rotate[part];
    int least = key->x, most = key->x;

    while (key->time < motion->time)
    {
        key++;
        least = key->x < least ? key->x : least;
        most = key->x > most ? key->x : most;
    }
    return (angle - (least + most) / 2) / 4;
}

static int guarding;    /* WALK_GUARD is held */
static int flipping;    /* the second jump, see JumpAgain() */
static int looking;     /* WALK_LOCK is held, and there was nobody to lock when it was pressed: it looks around */

/* Who dies by fire, or on a floor that burns: the body is in flames for a while and then it is gone. It stays in HumanGroup, asleep, as
 * there are pointers to it in many places. The bosses do not, as the scenes need them */
enum { BURNING = 60 /* steps, once on the floor */ };
static struct { Humanoid *human; int left; } fires[COUNT(HumanGroup)];

/* Whether what has that conflict is an item that burns */
static int Burns(int conflict)
{
    int item;

    if (ConflictObject[conflict].common != (Humanoid *)CONFLICT_OWNER_ITEM)
        return 0;
    item = GetItemType(conflict);
    return item == ITEM_FIRE || item == ITEM_NAPALM || item == ITEM_JIRAI || item == ITEM_LIGHTNINGBOLT;
}

static void Ignite(Humanoid *human)
{
    int i, free = -1;

    if ((human->type & PAGE_MASK) == PAGE_BOSS || human->type == NINKEN || human == StagePlayer)
        return;
    for (i = 0; i < COUNT(fires); i++)
        if (fires[i].human == human)
            return;
        else if (fires[i].human == 0)
            free = i;
    if (free >= 0)
        fires[free].human = human, fires[free].left = BURNING;
}

/* After ActivateHumans(), which would wake up those that are gone */
static void Burn(void)
{
    int i;

    for (i = 0; i < Humans; i++)
        if (HumanGroup[i]->status == STAT_DEAD && (HumanGroup[i]->map.attrib & MAP_DAMAGE))
            Ignite(HumanGroup[i]);
    for (i = 0; i < COUNT(fires); i++)
    {
        Humanoid *human = fires[i].human;

        if (human == 0)
            continue;
        if (!is_humanoid_on_stage_(human) || human->life != 0)
        {
            fires[i].human = 0;
            continue;
        }
        if (fires[i].left > 0)
        {
            if (GameClock % 2 == 0)
            {
                VECTOR at = {rand() % 200 - 100, rand() % 200 - 100, rand() % 200 - 100};

                SetFrame(&at, 3 * FIXED_ONE, 20, &human->model->object[rand() % human->model->n]->locate);
            }
            if (human->status == STAT_DEAD && --fires[i].left == 0)
                spawn_smoke_burst_(human->locate, 500, 30, 30);
        }
        if (fires[i].left == 0)
            human->attribute |= ATTR_SUSPEND;
    }
}

static int resting;     /* PlayMotion() did not go on in the last step: see there */
static int surveyed;    /* what WalkRadar() knows is of this stage */
static int bank[4];     /* x, z, where the player looked and y before the step */
static int backing;     /* the legs of the player run backwards, see PlayMotion(): */
static int stepped;     /* and one of them has just touched the floor, which has not sounded yet */

/* This comes after HUMAN.C has pushed the player away from walls and bodies, and before the player moves */
extern void __real_HumanActionControl(Humanoid *human);

void __wrap_HumanActionControl(Humanoid *human)
{
    MotionManager *motion = human->motion;
    int mid = motion->mid, count = motion->count, quiet, parries;

    if (human != StagePlayer)
    {
        int life = human->life, burns = (human->attribute & ATTR_HIT) && Burns(human->vector.pad);

        __real_HumanActionControl(human);
        if (burns && life > 0 && human->life == 0)
            Ignite(human);
        return;
    }
    /* Getting out of the water takes 40 steps at the very edge. A body in the way pushed the player back in, where the game
     * takes who falls for somebody who already swims, and draws all of the body cut by the bank */
    if (mid == MOT_SWIM_EXIT && (human->attribute & ATTR_PUSH))
    {
        human->locate->vx = bank[0];
        human->locate->vz = bank[1];
        human->rotate->vy = bank[2];
    }
    /* Where the map has nothing, as in the rocks at the end of the river, HUMAN.C has the player falling, and the game takes who is
     * not in water for somebody who gets out of it: standing up in the middle of the river, with all of the body showing, and
     * sinking. There is nothing to get out to, so the swimmer stays where the water was */
    if ((mid == MOT_SWIM || mid == MOT_SWIM_STROKE) && human->map.level == LEVEL_NONE)
    {
        human->locate->vx = bank[0];
        human->locate->vz = bank[1];
        human->locate->vy = human->map.level = bank[3];
        human->vector.vx = human->vector.vy = human->vector.vz = 0;
        human->map.height = 0;
        human->map.attrib = MAP_WATER;
        human->attribute &= ~(ATTR_FALL | ATTR_BUOYANT);
    }
    /* Touching a wall or somebody, HUMAN.C makes the player run ahead at full speed: with somebody locked, into that one. When it
     * has stopped the player, it is at the edge of the map */
    if (engaged && OnFoot(mid) && (human->attribute & (ATTR_WALL | ATTR_PUSH)) && (human->vector.vx != 0 || human->vector.vz != 0))
    {
        human->vector.vx = move_x;
        human->vector.vz = move_z;
        human->rotate->vy = face_yaw;
    }
    /* WALK_GUARD guards whatever the legs do. The game parries only who steps back, so for a blow that is
     * what it is told */
    parries = guarding && (human->attribute & ATTR_HIT) && OnFoot(mid) &&
              (human->status == STAT_ENGAGE || human->status == STAT_CHASE);
    quiet = backing && mid == MOT_CHASE_BACK ? stepped ? 1 /* the one that sounds */ : QUIET : resting ? QUIET : 0;
    if (parries)
        motion->mid = MOT_CHASE_BACK;
    else if (quiet) /* the steps that sound were already heard */
        motion->count = quiet;
    stepped = 0;
    __real_HumanActionControl(human);
    if (parries && motion->mid == MOT_CHASE_BACK) /* it did not count */
        motion->mid = mid;
    else if (!parries && quiet && motion->mid == mid && motion->count == quiet)
        motion->count = count;
}

/* A motion of the player, or 0 */
static const MotionDataType *Motion(const MotionManager *manager, int mid)
{
    const MotionRegistType *row = manager->motreg;

    while (row->mid >= 0 && row->mid != mid)
        row++;
    return row->mid < 0 ? 0 : row->motion;
}

/* What the keys of a part say at `at`, in STICK_ONE of a step, in straight lines */
static void Sample(const MotionElementType *key, int at, int out[3])
{
    int much, long_;

    while (key[1].time * STICK_ONE < at)
        key++;
    much = at - key->time * STICK_ONE;
    long_ = (key[1].time - key->time) * STICK_ONE;
    if (long_ <= 0) /* two at the same time, see CheckKeys() */
        much = 0, long_ = 1;
    out[0] = key->x + (key[1].x - key->x) * much / long_;
    out[1] = key->y + (key[1].y - key->y) * much / long_;
    out[2] = key->z + (key[1].z - key->z) * much / long_;
}

/* The pose of the player. The legs go as fast as the player does, between two steps of the motion if it has to be, and with
 * somebody locked the hips turn to where the player goes while the rest keeps looking at that one. The game has no steps to
 * the sides but crouching. Moving with somebody locked, all above the hips is the guard with which the game steps back, and
 * all below them is the run, which goes backwards to step back: in the motion of the game the feet hardly move, and slid.
 * Crouching, the body goes some of the way back to standing, for a crouch that is less deep, with the feet still on the floor.
 * While WALK_GUARD is held with the weapon out, all above the hips is that guard, whatever the legs do, with the sword down as in the
 * PS1, from where the parry raises it. With somebody locked and without WALK_GUARD, Rikimaru has it some of the way up, where it is seen.
 * All of it is only in the matrices: the angles are still those of the game */
extern short __real_PlayMotion(MotionManager *motion, short mode);

short __wrap_PlayMotion(MotionManager *motion, short mode)
{
    enum { PARTS = 15, SLOWEST = STICK_ONE / 2, FASTEST = 2 * STICK_ONE, MOST = 680 /* 60 degrees */, FEWEST = 24 };
    typedef struct
    {
        int place[3];
        SVECTOR rotate[PARTS];
    } Pose;
    static Pose last, next;
    enum { UPPER = PARTS /* the waist again, for what is above it */, PLACE, DRAWN, BLENDS = 5 /* steps */, AIMING = 2 /* of them */, PARRY = 50 /* % */ };
    static int phase, posed = -1, hips;
    static int drawn[DRAWN][3], from_[DRAWN][3], blend = BLENDS, kind, stride, sway, raised, gripped;
    int target[DRAWN][3], was = kind;
    const MotionDataType *run = 0, *guard = 0, *parry;
    MATRIX waist, upper, torso;
    Humanoid *human = StagePlayer;
    ModelArchiveType *model = motion->model;
    int mid = motion->mid, squat = mid >= MOT_SQUAT_WALK_F && mid <= MOT_SQUAT_WALK_L, parts, natural, rate, way = 0, blocks, flips, i, k;
    short result;

    if (human == 0 || motion != human->motion || mode == 0)
        return __real_PlayMotion(motion, mode);
    resting = 0;
    natural = abs((s8)motion->motion->orderspd) + abs((s8)motion->motion->sidespd);
    rate = SquareRoot0(human->vector.vx * human->vector.vx + human->vector.vz * human->vector.vz);
    blocks = guarding && OnFoot(mid) && (human->attribute & ATTR_WEAPON_DRAWN);
    kind = engaged && steering && OnFoot(mid) ? mid == MOT_CHASE_BACK ? 2 : 1 : blocks ? 3 : 0;
    if (kind != 0 && ((run = Motion(motion, MOT_CHASE)) == 0 || (guard = Motion(motion, MOT_CHASE_BACK)) == 0 || motion->n < PARTS ||
                      run->n < PARTS || guard->n < PARTS || run->time < 2 || guard->time < 2))
        kind = 0;
    backing = kind == 2;
    if (engaged && steering && rate > 0 && OnFoot(mid))
    {
        way = Fold(ratan2(-human->vector.vx, -human->vector.vz) - human->rotate->vy + (mid == MOT_CHASE_BACK ? ANGLE_HALF : 0));
        way = way > MOST ? MOST : way < -MOST ? -MOST : way;
    }
    i = (way - hips) / 3;
    hips = abs(way - hips) <= FEWEST ? way : hips + (abs(i) >= FEWEST ? i : way > hips ? FEWEST : -FEWEST);
    if (motion->count < 0 || FindMove(mid) == 0 || natural == 0 || motion->loop < 0 || !(squat || steering))
    {
        result = __real_PlayMotion(motion, mode);
        posed = -1;
        for (i = 0; i < PARTS && i < motion->n; i++)
        {
            target[i][0] = model->object[i]->rotate.vx;
            target[i][1] = model->object[i]->rotate.vy;
            target[i][2] = model->object[i]->rotate.vz;
        }
        for (k = 0; k < 3; k++)
            target[PLACE][k] = model->object[0]->locate.coord.t[k];
    }
    else
    {
        /* crouching, some of the speed is in how long the step is */
        rate = rate * STICK_ONE * (squat ? 4 : 5) / (natural * 5);
        rate = rate < SLOWEST ? SLOWEST : rate > FASTEST ? FASTEST : rate;
        parts = motion->n < PARTS ? motion->n : PARTS;
        if (posed != mid)
            phase = STICK_ONE;
        phase += rate;
        for (resting = posed == mid; phase > STICK_ONE || posed != mid; phase -= STICK_ONE)
        {
            last = next;
            __real_PlayMotion(motion, mode);
            for (i = 0; i < parts; i++)
                next.rotate[i] = model->object[i]->rotate;
            for (k = 0; k < 3; k++)
                next.place[k] = model->object[0]->locate.coord.t[k];
            if (posed != mid)
                last = next;
            posed = mid;
            resting = 0;
            if (motion->count <= 1 || motion->count == motion->motion->time / 2) /* a step that sounds is not jumped over */
            {
                phase -= STICK_ONE;
                break;
            }
        }
        result = motion->count;
        for (i = 0; i < parts; i++)
        {
            ModelType *part = model->object[i];
            SVECTOR *from = &last.rotate[i], *to = &next.rotate[i], angles = *to;
            int much = phase < STICK_ONE ? phase : STICK_ONE;

            part->rotate.vx = from->vx + Fold(to->vx - from->vx) * much / STICK_ONE;
            part->rotate.vy = from->vy + Fold(to->vy - from->vy) * much / STICK_ONE;
            part->rotate.vz = from->vz + Fold(to->vz - from->vz) * much / STICK_ONE;
            if (squat && (i == THIGH_R || i == THIGH_L))
                part->rotate.vx += Stride(motion->motion, i, part->rotate.vx);
            for (k = 0; k < 3 && i == 0; k++)
                part->locate.coord.t[k] = last.place[k] + (next.place[k] - last.place[k]) * much / STICK_ONE;
            UpdateCoordinate(part);
            target[i][0] = part->rotate.vx;
            target[i][1] = part->rotate.vy;
            target[i][2] = part->rotate.vz;
            part->rotate = angles;
        }
        for (k = 0; k < 3; k++)
            target[PLACE][k] = model->object[0]->locate.coord.t[k];
    }
    if (motion->n < PARTS)
        return result;
    flips = flipping && mid == MOT_JUMP_BACK;
    if (flips) /* the one backwards from its end to its start: it turns ahead */
    {
        int at = motion->motion->time - 1 - (motion->count > 0 ? motion->count : 0);

        at = (at < 0 ? 0 : at) * STICK_ONE;
        for (i = 0; i < PARTS; i++)
            Sample(motion->motion->rotate[i], at, target[i]);
        Sample(motion->motion->locate, at, target[PLACE]);
        target[PLACE][1] = target[PLACE][1] * model->rotate.pad / FIXED_ONE;
        if (flipping == 1)
        {
            flipping = 2;
            memcpy(from_, drawn, sizeof(drawn));
            blend = 0;
        }
    }
    for (k = 0; k < 3; k++)
        target[UPPER][k] = target[MODEL_PART_WAIST][k];
    if (kind != 0)
    {
        int whole = run->time * STICK_ONE, far, natural_run = abs((s8)run->orderspd), before = stride;

        rate = SquareRoot0(human->vector.vx * human->vector.vx + human->vector.vz * human->vector.vz);
        far = natural_run > 0 ? rate * STICK_ONE / natural_run : 0;
        if (kind == 2)
        {
            stride = ((stride - far) % whole + whole) % whole;
            stepped |= stride > before || (stride < whole / 2) != (before < whole / 2);
            for (i = 0; i < PARTS; i++)
                if (i == MODEL_PART_WAIST || (i >= THIGH_R && i < THIGH_L + 3))
                    Sample(run->rotate[i], stride, target[i]);
            Sample(run->locate, stride, target[PLACE]);
            target[PLACE][1] = target[PLACE][1] * model->rotate.pad / FIXED_ONE; /* as in ACTION.C */
        }
        else
        {
            if (mid == MOT_CHASE && motion->count >= 0)
                stride = motion->count * STICK_ONE % whole;
            sway = (sway + far) % (guard->time * STICK_ONE);
            /* Ayame blocks half of the way from how she stands to where a parry puts her hands */
            parry = kind == 3 && (character & 1) ? Motion(motion, MOT_ENGAGE) : 0;
            for (i = 0; i < PARTS; i++)
                if (i < THIGH_R || i >= THIGH_L + 3)
                {
                    int *to = target[i == MODEL_PART_WAIST ? UPPER : i], there[3];

                    if (parry == 0 || parry->n < PARTS)
                    {
                        Sample(guard->rotate[i], sway, to);
                        continue;
                    }
                    Sample(parry->rotate[i], 0, there);
                    for (k = 0; k < 3; k++)
                        to[k] += Fold(there[k] - to[k]) * PARRY / 100;
                }
        }
    }
    if (kind != was)
    {
        memcpy(from_, drawn, sizeof(drawn));
        blend = 0;
    }
    if (!OnFoot(mid) && !flips) /* a blow, a parry... at once */
        blend = BLENDS;
    blend += blend < BLENDS;
    for (i = 0; i < DRAWN; i++)
        for (k = 0; k < 3; k++)
            drawn[i][k] = blend == BLENDS ? target[i][k]
                                          : from_[i][k] + (i == PLACE ? target[i][k] - from_[i][k] : Fold(target[i][k] - from_[i][k])) * blend / BLENDS;
    if (!OnFoot(mid))
        raised = gripped = 0;
    else if (!(character & 1)) /* Rikimaru has the sword as high when he blocks as before and after, but then with the point down and across, as in the parry */
    {
        int to = locked != 0 || blocks || (mid & 0xFF00) == MOT_ENGAGE ? AIMING : 0;

        raised += (raised < to) - (raised > to);
        gripped += blocks ? gripped < BLENDS : -(gripped > 0);
    }
    if (!flips && hips == 0 && kind == 0 && blend == BLENDS && raised == 0 && gripped == 0)
        return result;
    for (i = 0; i < PARTS; i++)
    {
        ModelType *part = model->object[i];
        SVECTOR angles = part->rotate;

        part->rotate.vx = drawn[i][0];
        part->rotate.vy = drawn[i][1];
        part->rotate.vz = drawn[i][2];
        UpdateCoordinate(part);
        part->rotate = angles;
    }
    {
        /* the hips turn about the vertical, from outside; and what is above them stays as it would be without that */
        SVECTOR angles = {drawn[UPPER][0], drawn[UPPER][1], drawn[UPPER][2]}, turned = {0, hips, 0};
        MATRIX *below = &model->object[MODEL_PART_WAIST]->locate.coord, *above = &model->object[MODEL_PART_TORSO]->locate.coord;

        RotMatrixYXZ(&turned, &torso);
        Times(&torso, below, &waist, 0);
        RotMatrixYXZ(&angles, &upper);
        Times(&upper, above, &torso, 0);
        memcpy(below->m, waist.m, sizeof(waist.m));
        Times(&waist, &torso, &upper, 1);
        memcpy(above->m, upper.m, sizeof(upper.m));
        for (k = 0; k < 3; k++)
            below->t[k] = drawn[PLACE][k];
    }
    if (raised > 0)
    {
        Turned(model->object[ARM_R], -400 * raised / BLENDS, 0, 0);
        Turned(model->object[MODEL_PART_WEAPON_HAND_0], -300 * raised / BLENDS, 300 * raised / BLENDS, 0);
    }
    if (gripped > 0)
        Turned(model->object[MODEL_PART_WEAPON_HAND_0], 300 * gripped / BLENDS, -300 * gripped / BLENDS, 0);
    return result;
}

void __wrap_MoveHumanoid(Humanoid *human, short ordr, short side)
{
    enum { CROUCHED = 190 }; /* percent of what the PS1 goes crouching */
    const MotionDataType *motion;
    int mid = human->motion->mid, speed;

    __real_MoveHumanoid(human, ordr, side);
    /* The game has four dashes. With the speed of the nearest one, it goes to where the stick is */
    if (human == StagePlayer && dash_lasts > 0 && Dashing(mid))
    {
        int along = (s8)ordr, across = (s8)side, speed = SquareRoot0(along * along + across * across);
        int to;

        /* those of Ayame to the sides last less and are as fast to both: with this they go as far as those of Rikimaru */
        if ((character & 1) && (mid == MOT_CHASE_DASH_RIGHT || mid == MOT_CHASE_DASH_LEFT))
            speed = speed * (mid == MOT_CHASE_DASH_RIGHT ? 94 : 113) / 100;

        if (dash_aside < 0)
            dash_aside = dash_yaw - human->rotate->vy & ANGLE_FULL - 1;
        to = human->rotate->vy + dash_aside;

        human->vector.vx = -rsin(to) * speed / FIXED_ONE;
        human->vector.vz = -rcos(to) * speed / FIXED_ONE;
        return;
    }
    if (human == StagePlayer && engaged && OnFoot(mid))
    {
        motion = human->motion->motion;
        if ((u8)ordr == motion->orderspd && (u8)side == motion->sidespd)
        {
            human->vector.vx = move_x;
            human->vector.vz = move_z;
        }
        return;
    }
    if (human == StagePlayer && mid == MOT_SWIM_STROKE)
    {
        human->vector.vx = human->vector.vx * FASTER / 100;
        human->vector.vz = human->vector.vz * FASTER / 100;
        return;
    }
    if (human != StagePlayer || FindMove(mid) == 0)
        return;
    motion = human->motion->motion;
    if ((u8)ordr != motion->orderspd || (u8)side != motion->sidespd)
        return; /* a jump or a blow */
    speed = (steering ? go_speed : STICK_ONE) * (mid >= MOT_SQUAT_WALK_F && mid <= MOT_SQUAT_WALK_L ? CROUCHED : 100) / 100 * FASTER / 100;
    human->vector.vx = human->vector.vx * speed / STICK_ONE;
    human->vector.vz = human->vector.vz * speed / STICK_ONE;
}

static int camera_yaw; /* the camera is behind this, as Humanoid.rotate: see PlaceCamera() */
static void *scenes;
static u8 *tables;
static TItemLayout *placed; /* the items on the map */

/* Whether a character is seen, so animated and drawn: here only by how far it is */
long DrawClip(ModelType *model, long *xy)
{
    const long *at = model->locate.coord.t;

    return abs(at[0] - ViewInfo.vpx) > FAR_AWAY || abs(at[2] - ViewInfo.vpz) > FAR_AWAY ? -1 : 0;
}

/* Models: a WalkModel is what the game takes for the file. The screens give whole paths, such as
 * K:/WORK/CDIMAGE/DEMO/number.tim with \\, and free what they get */
u_long *FileRead(u8 *name)
{
    char path[40];
    const char *file = (char *)name;
    int i, model;

    if (strcmp(file, fmt_stage_cad) == 0)
        return scenes;
    if (strcmp(file, path_anim_tanka_tpd) == 0) /* its pictures are already in the VRAM: an empty pack */
        return vcalloc(8, 0);
    if (name[1] != ':')
    {
        /* the people and the weapons of the editor are others, whose textures are where its own packs have them */
        sprintf(path, WalkTrial && (strncmp(file, path_human, 6) == 0 || strncmp(file, path_human_weapon, 7) == 0) ? "trial/%s" : "%s", file);
        return (u_long *)host.open(path);
    }
    for (i = 0; name[i] != 0; i++)
        if (name[i] == '\\')
            file = (char *)name + i + 1;
    model = i <= 4 ? 0 : strcmp((char *)name + i - 4, ".mad") == 0 ? 1 : strcmp((char *)name + i - 4, ".tmd") == 0 ? 2 : 0;
    strcpy(path, model == 2 ? path_human_weapon : model ? path_human : "menu/");
    if (strlen(path) + strlen(file) >= sizeof(path))
        SystemOut(name);
    for (i = strlen(path); (path[i] = *file) != 0; i++, file++)
        if (model && *file == '.')
        {
            strcpy(path + i, ".mad");
            break;
        }
        else if (model ? *file >= 'a' && *file <= 'z' : *file >= 'A' && *file <= 'Z')
            path[i] ^= 0x20;
    if (!model)
        return host.read(path).data;
    return memcpy(valloc(sizeof(WalkModel)), host.open(path), sizeof(WalkModel));
}

/* What the scenes of CHRANIM.C use of other files */
void StartDrawing(void)
{
    DrawStart();
    GameClock++;
}
void EndDrawing(short sync)
{
    if (WalkBriefing)
        MenuBriefing(host.playing());
    host.frame();
}
int VSync(int count)
{
    do
        host.frame();
    while ((count -= 2) > 0);
    return 0;
}
void PlayMusicFormID(s32 id) { host.play(id, id >= 100); }
void CdaStop(void) { host.play(-1, 0); }

/* CVArun() takes each part of the scene as over, one per frame, so it all still happens */
void WalkSkipScene(void)
{
    enum { LATE = 30000 }; /* more than MAX_SCENE, and there are fewer parts than what is left up to 32767 */

    if (VoiceMode != 0 && CVAtime < LATE)
        CVAtime = LATE;
}
int CdaGetCurrentLength(void) { return 1; }

/* SetupSE() leaves only the start of the file, in use already: the malloc() of KOS shrinks in place */
void *vrealloc(void *memory, u32 size) { return realloc(memory, size); }
void *vmemoryGC(void *memory) { return memory; }

void *vcalloc(u32 size, u8 value) { return memset(valloc(size), value, size); }

ModelArchiveType *LoadModelArchive(u_long *data, ModelType *parent)
{
    const WalkModel *file = (const WalkModel *)data;
    ModelArchiveType *archive = vcalloc(sizeof(*archive), 0);
    int i;

    INITIALIZE_MODEL_STATE(archive, &parent->locate);
    archive->n = file->pieces;
    archive->object = valloc(file->pieces * sizeof(*archive->object));
    for (i = 0; i < file->pieces; i++)
    {
        ModelType *model = archive->object[i] = vcalloc(sizeof(*model), 0);
        GsCOORDINATE2 *super = file->parent[i] < 0 ? &archive->locate : &archive->object[file->parent[i]]->locate;

        INITIALIZE_MODEL_STATE(model, super);
        model->locate.coord.t[0] = file->offset[i][0];
        model->locate.coord.t[1] = file->offset[i][1];
        model->locate.coord.t[2] = file->offset[i][2];
        model->object.tmd = data; /* the disguise changes it */
    }
    archive->rotate.pad = file->offset[0][1];
    return archive;
}

void DisposeModelArchive(ModelArchiveType *archive)
{
    int i;

    for (i = 0; i < archive->n; i++)
        vfree(archive->object[i]);
    vfree(archive->object);
    vfree(archive);
}

OrnamentType *LoadOrnament(u_long *data)
{
    OrnamentType *ornament = vcalloc(sizeof(*ornament), 0);

    ornament->object.tmd = data;
    return ornament;
}

void DisposeModel(ModelType *model) { vfree(model); }
void DisposeOrnament(OrnamentType *ornament) { vfree(ornament); }
short DrawOrnament(OrnamentType *ornament) /* as DrawModelArchive(): see WalkWeapon() */
{
    MATRIX matrix;

    if (WalkMenu)
    {
        GsGetLs(&ornament->locate, &matrix);
        GsSetLsMatrix(&matrix);
        DrawPiece(ornament->object.tmd, 0);
    }
    return 0;
}
void UpdateOrnament(OrnamentType *ornament, short rotation) {}

/* An IndexArrayType with room after it: on the far edge of its area the game reads up to
 * array[4][4] */
typedef struct SafeIndex
{
    long index;
    area_node_index array[(AREA_INDEX_AXIS_SIZE + 1) * AREA_INDEX_AXIS_SIZE + 2];
    struct SafeIndex *next;
} SafeIndex;
static SafeIndex *indexes; /* those of the last map checked */

static void FreeIndexes(SafeIndex *index)
{
    while (index != 0)
    {
        SafeIndex *next = index->next;

        vfree(index);
        index = next;
    }
}

static int CheckArea(const MotionFile *file)
{
    u8 *data = file->data;
    NodeIndexType *row = file->data;
    u32 rows = 0, i;

    do
    {
        if ((rows + 1) * sizeof(*row) > file->size)
            return -1;
    } while (row[rows++].index != 0);
    if (rows == 1)
        return -1;
    for (; row->index != 0; row++)
    {
        u32 at = row->index, count = row->n < 0 ? -row->n : row->n;
        const AreaNodeType *node;

        if (row->n < 0)
        {
            const IndexArrayType *source = (const IndexArrayType *)(data + at);
            SafeIndex *index;

            if ((at & 3) || at > file->size || file->size - at < sizeof(*source) ||
                row->x2 <= row->x1 || row->z2 <= row->z1)
                return -1;
            index = malloc(sizeof(*index));
            if (index == 0)
                return -1;
            memset(index, -1, sizeof(*index)); /* AREA_NODE_INDEX_NONE */
            index->next = indexes;
            indexes = index;
            index->index = at = source->index;
            for (i = 0; i < AREA_INDEX_AXIS_SIZE * AREA_INDEX_AXIS_SIZE; i++)
            {
                index->array[i] = source->array[i / AREA_INDEX_AXIS_SIZE][i % AREA_INDEX_AXIS_SIZE];
                if (index->array[i] < AREA_NODE_INDEX_NONE)
                    return -1;
            }
            row->index = (u8 *)index - data; /* LoadAreaMap() adds `data` */
        }
        if ((at & 1) || at > file->size || count > (file->size - at) / sizeof(*node))
            return -1;
        for (node = (const AreaNodeType *)(data + at); count > 0; count--, node++)
            if (node->x2 < node->x1 || node->z2 < node->z1 || node->x2 - node->x1 >= 0x7FFF ||
                node->z2 - node->z1 >= 0x7FFF)
                return -1;
    }
    return 0;
}

/* The memory of the PS1 at that address */
static void *At(u32 address)
{
    u8 *slice = tables;
    int i;

    for (i = 0; i < COUNT(slices); slice += slices[i++].size)
        if (address - slices[i].address < slices[i].size)
            return slice + (address - slices[i].address);
    SystemOut((unsigned char *)"BAD POINTER IN MAIN.EXE");
    return 0;
}

#define RELOCATE(pointer) ((pointer) = (pointer) == 0 ? 0 : At((u32)(pointer)))

static int CheckLayout(const MotionFile *file)
{
    const LayoutSaveData *layout = file->data;
    const HumanDataType *kind;
    int i;

    if (file->size < sizeof(*layout))
        return -1;
    for (i = 0; i < MAX_ENEMIES; i++)
    {
        const TEnemyLayout *at = &layout->enemies[i];

        if (at->type == CHARACTER_KIND_END)
            continue;
        for (kind = HumanData; kind->type != CHARACTER_KIND_END && kind->type != at->type; kind++)
            ;
        if (kind->type == CHARACTER_KIND_END || at->nPath < 0 || at->nPath > COUNT(at->path) ||
            THINK1_FROM_MIX(at->ThinkType) >= N_THINK1_PROGRAMS || THINK2_FROM_MIX(at->ThinkType) >= N_THINK2_PROGRAMS ||
            THINK3_FROM_MIX(at->ThinkType) >= N_THINK3_PROGRAMS || THINK4_FROM_MIX(at->ThinkType) >= N_THINK4_PROGRAMS)
            return -1;
    }
    for (i = 0; i < MAX_ITEMS; i++)
        if ((s32)layout->items[i].type != ITEM_NONE && (u32)layout->items[i].type >= ITEM_N)
            return -1;
    return 0;
}

/* In STAGE.C each event starts the next ones, at once if it can, so they must not go around */
static int CheckEvents(const MotionFile *file)
{
    const EventSeqType *event = file->data;
    u8 ends[256]; /* by id */
    int count, i, pass;

    memset(ends, 1, sizeof(ends));
    for (count = 0;; count++)
    {
        if (count * sizeof(*event) + 4 > file->size)
            return -1;
        if (event[count].header.word == EVENT_TABLE_END)
            break;
        if ((count + 1) * sizeof(*event) > file->size || event[count].mode > EVTRIG_MUSIC)
            return -1;
        ends[event[count].header.route.id] = 0;
    }
    for (pass = 0; pass < count; pass++)
        for (i = 0; i < count; i++)
            if (ends[event[i].header.route.next1] && ends[event[i].header.route.next2])
                ends[event[i].header.route.id] = 1;
    for (i = 0; i < count; i++)
        if (!ends[event[i].header.route.id])
            return -1;
    return 0;
}

/* The rows of STAGE.CON for AddMisc(). The others are for stage.c */
typedef struct
{
    s16 kind, id;
    s32 type, x, y, z, a, b, c;
} EffectRow;
#define ROW_EFFECT 11
static MotionFile construction, water;

/* And leaves in the tables of MISC.C only the models that they use, the only ones that extract.py takes */
static int CheckEffects(void)
{
    const EffectRow *row = construction.data, *end = row + construction.size / sizeof(*row);
    u8 doors[N_DOOR_TYPES] = {0}, pitfalls[N_PITFALL_TYPES] = {0};
    int i;

    for (; row < end; row++)
    {
        if (row->kind != ROW_EFFECT)
            continue;
        if ((u32)row->type > MISC_SOUND || (row->type == MISC_DOOR && (u32)row->b >= N_DOOR_TYPES) ||
            (row->type == MISC_PITFALL && (u32)row->b >= N_PITFALL_TYPES) ||
            (row->type == MISC_SPRITE && (u32)row->a >= N_MISC_SPRITE_TYPES))
            return -1;
        if (row->type == MISC_DOOR)
            doors[row->b] = 1;
        if (row->type == MISC_PITFALL)
            pitfalls[row->b] = 1;
    }
    for (i = 0; i < N_DOOR_TYPES; i++)
        if (!doors[i])
            DoorData[i].Model[0] = DoorData[i].Model[1] = (ModelType *)MODEL_ARCHIVE_NONE;
    for (i = 0; i < N_PITFALL_TYPES; i++)
        if (!pitfalls[i])
            PitfallData[i].Model[0] = PitfallData[i].Model[1] = (ModelType *)MODEL_ARCHIVE_NONE;
    return 0;
}

/* In place of those of the last stage. The game keeps in the VRAM four copies of each texture, from which it takes one that moves, and
 * the screens are drawn over them (the water was white, with pieces of letters): so WalkRestart() makes them again */
static int SetupScrolls(const MotionFile *file)
{
    extern void UpdateTexScroll(TEffectSlot *slot);
    const EffectRow *row = construction.data, *end = row + construction.size / sizeof(*row);
    int count = 0, i;

    for (i = 0; i < N_EFFECT_SLOTS; i++)
        if (EffectSlot[i].proc == UpdateTexScroll)
            EffectSlot[i].proc = 0;
    TexScrollX = TEXSCROLL_VRAM_ORIGIN_X;
    TexScrollY = TEXSCROLL_VRAM_ORIGIN_Y;
    for (; row < end; row++)
        if (row->kind == ROW_EFFECT && row->type == MISC_TEXSCROLL && DrawScroll(file, count++, row->y, row->z) < 0)
            return -1;
    return 0;
}

int DrawVerse(const MotionFile *file, int number, GsIMAGE *image); /* draw.c */

/* The poem that Kataoka writes before dying, for Rikimaru and with the Japanese voices: six pictures, after the textures that move */
short GetTIMpackInfo(u_long *data, GsIMAGE *image, int index)
{
    memset(image, 0, sizeof(*image));
    if (DrawVerse(&water, index - N_TANKA_SPRITES, image) < 0)
        SystemOut((u8 *)"BAD POEM");
    return 0;
}

static void HidePoem(void)
{
    int i;

    for (i = 0; i < N_TANKA_SPRITES && StageID == STAGE_ID_CORRUPT_MINISTER && character == RIKIMARU_0; i++)
    {
        TANKA_SPRITES_[i]->attribute |= MODEL_ATTR_HIDDEN;
        TANKA_SPRITES_[i]->sprite.r = TANKA_SPRITES_[i]->sprite.g = TANKA_SPRITES_[i]->sprite.b = 0;
    }
}

/* As LoadConstruction(), all but the textures, which go on moving */
static void ResetEffects(void)
{
    const EffectRow *row = construction.data, *end = row + construction.size / sizeof(*row);

    ResetAllMisc();
    for (; row < end; row++)
        if (row->kind == ROW_EFFECT && row->type != MISC_TEXSCROLL)
            AddMisc(row->type, row->x, row->y, row->z, row->a, row->b, row->c);
}

#define MAX_SCENE 3000 /* frames */

static int CheckScenes(const MotionFile *file)
{
    const CVAType *command = file->data;
    u32 i;

    for (i = 0;; i++)
    {
        if ((i + 1) * sizeof(*command) > file->size)
            return -1;
        if (command[i].mode == CVA_CMD_END)
            break;
        if (command[i].mode == CVA_CMD_WAIT &&
            (command[i].payload.wait.frames < 0 || command[i].payload.wait.frames > MAX_SCENE))
            return -1;
        if (command[i].mode == CVA_CMD_EFFECT && command[i].payload.effect.kind == CVA_EFFECT_FADE &&
            (u16)command[i].payload.effect.parameters.fade.frames > 1000) /* it is a depth */
            return -1;
        if (command[i].mode == CVA_CMD_TELOP && command[i].payload.telop.text_offset != CVA_TELOP_CLEAR)
        {
            u32 at = command[i].payload.telop.text_offset, end;

            for (end = at; end < file->size && end - at < sizeof(TelopText); end++)
                if (((u8 *)file->data)[end] == 0)
                    break;
            if (end >= file->size || end - at >= sizeof(TelopText))
                return -1;
        }
    }
    /* what stops CVAupdate() */
    return i > 0 && command[i - 1].mode == CVA_CMD_WAIT && command[i - 1].payload.wait.frames == 0 ? 0 : -1;
}

static void KillEverybody(void)
{
    ClearItemLayout();
    reset_effects_();
    while (Humans > 0)
    {
        Humanoid *human = HumanGroup[0];

        if (human->trace != 0)
        {
            vfree(human->trace->point);
            vfree(human->trace);
        }
        KillHumanoid(human);
    }
}

/* What is of the last player */
static void Forget(void)
{
    locked = 0;
    dash_lasts = 0;
    engaged = turning = surveyed = 0;
    memset(fires, 0, sizeof(fires));
    SystemFlag &= ~SYSFLAG_PAUSE; /* it could have been left from there */
    VoiceMode = 0;
    MotionUpdateMode = 0;
}

/* What WalkInit() does only the first time, or for any stage */
static void InitEngine(void)
{
    GsInitCoordinate2(0, &World.locate);
    if (fInitialize == 0)
    {
        InitEffect();
        InitializeItem();
        InitializeInfoView();
    }
    conflict_objects[0].common = (void *)CONFLICT_OWNER_DOOR;
    initialise_default_player_cameras_();
    EngageLevel = 3 - gNannido;
    AreaMapLastY = 0;
}

/* For trial.c, which makes its own stages: without anybody; with the images in the VRAM; and before the first step, with everybody there */
void WalkTrialClear(void)
{
    int i;

    if (fInitialize != 0)
        KillEverybody();
    for (i = 0; i < N_EFFECT_SLOTS; i++) /* nor the textures that move, whose place is now of others */
        EffectSlot[i].proc = 0;
    Forget();
    StagePlayer = DeadHumanoid = 0;
    VISIBLE_ENEMIES_ = 0;
}
void WalkTrialReady(void)
{
    character = CHOSEN_CHARACTER;
    InitEngine();
}
void WalkTrialBegin(void)
{
    WalkMenu = 0;
    Forget();
    VISIBLE_ENEMIES_ = 0;
    full_turn = StagePlayer->turn;
    camera_yaw = StagePlayer->rotate->vy;
}

/* As CreateStage() */
void WalkRestart(void)
{
    const TStageConfig *stage = &StageConfig[StageID];
    Humanoid *human;
    int i;

    WalkMenu = 0;
    Forget();
    KillEverybody();
    SetupScrolls(&water);
    HidePoem();
    ResetEffects();
    ActionHalt = ACTION_HALT_NONE;
    VISIBLE_ENEMIES_ = 0;
    DeadHumanoid = 0;
    human = StagePlayer = CamState.Owner = BreedLife(character, stage->px, stage->py, stage->pz, stage->pr);
    full_turn = human->turn;
    camera_yaw = human->rotate->vy;
    human->target = &World.locate;
    SetupThinkFunction(human, THINK_MIX_PLAYER);
    human->locate->vy = stage->py;
    UpdateCoordinate((ModelType *)human->model);
    human->slocate = *human->locate;
    CamState.Mode = CMODE_NORMAL;
    CamState.snap_pending = 1;
    for (i = 0; i < N_LOADOUT_ITEMS; i++)
        human->item[i] = ((TLinkInfo *)tenchu_state)->selItem[i];
    ItemCursor = ITEM_SHURIKEN;
    create_ninken_character_(character, StageID);
    RestoreItemLayout(placed);
    leLayoutEnemy(ENEMY_LAYOUT_GAMEPLAY);
    StartStageSequence();
}

void WalkSetup(const WalkSystem *system)
{
    host = *system;
    DrawGlyph = host.glyph;
    MenuState(); /* the volume of the opening, which comes before the title */
}

/* For menu.c */
MotionFile ReadFile(const char *name) { return host.read(name); }
void PlaySong(int id, int repeats) { host.play(id, repeats); }
void NextProcess(int id) { host.process(id); }
unsigned GamePad(void) { return host.play_pad(); }
int TypedKey(void) { return host.key(); }
void ShowStage(const MotionFile *map, const WalkProp *props, int count) { host.stage(map, props, count); }
void PlayMovie(int which) { host.movie(which); }
int MenuCard(int operation, void *data, int size) { return host.card(operation, data, size); }

static void RelocatePaths(char **paths)
{
    int i;

    for (i = 0; i < N_LANGUAGES; i++)
        RELOCATE(paths[i]);
}

int WalkTables(const MotionFile *file)
{
    u32 size = 0;
    int i;

    for (i = 0; i < COUNT(slices); i++)
        size += slices[i].size;
    if (file != 0 && file->size != size)
        return -1;
    if (file != 0)
        tables = file->data;
    for (i = 0; i < COUNT(imports); i++)
    {
        void *to = imports[i].to;

        /* InitializeInfoView() and InitMisc() put in these what they make, only once; the latter again for another stage */
        if (to == LifeBarStyle ? fInitialize == 0 : Misc_fInitial == 0 || (to != DoorData && to != PitfallData && to != SpriteData))
            memcpy(to, At(imports[i].address), imports[i].size);
    }
    /* The blows to the sides of Ayame could be followed by the next one, from 3 steps before contfrm, when they had not sounded nor hit */
    for (i = 0; i < COUNT(BattleDB); i++)
        if (BattleDB[i].contfrm > 0 && BattleDB[i].contfrm - 3 <= BattleDB[i].atks)
            BattleDB[i].contfrm = BattleDB[i].atks + 4;
    for (i = 0; HumanData[i].type != CHARACTER_KIND_END; i++)
    {
        RELOCATE(HumanData[i].name);
        RELOCATE(HumanData[i].mtbl);
        if (HumanData[i].mtbl != 0) /* it is in the file, still with the motions of the last time, which are freed */
            HumanData[i].mtbl->motion = 0;
    }
    for (i = 0; WeaponModel[i].wid != WEAPON_KIND_END; i++)
        RELOCATE(WeaponModel[i].name);
    for (i = 0; i < COUNT(Command); i++)
        RELOCATE(Command[i]);
    for (i = 0; i < COUNT(DeadEvents); i++)
        RELOCATE(DeadEvents[i]);
    for (i = 0; i < N_STAGE_APPEARANCE_TABLES; i++)
        RELOCATE(StageAppearance[i]);
    RelocatePaths(ITEM_SELECTION_SCREEN_PATHS);
    RelocatePaths(ITEM_HELP_ARCHIVE_PATHS);
    RelocatePaths(STAGE_RESULT_BACKGROUND_PATHS);
    RelocatePaths(STAGE_RESULT_RANK_ARCHIVE_PATHS);
    RelocatePaths(GAME_OVER_FADE_PREFIXES);
    RelocatePaths(GAME_OVER_ARCHIVE_PATHS);
    for (i = 0; i < N_LANGUAGES * N_STAGE_CONFIGS; i++)
    {
        RELOCATE(BriefingAssets[0][i].background);
        RELOCATE(BriefingAssets[0][i].foreground);
    }
    /* The text in Japanese goes with what is said, whose language is not that of the rest: 1/256 of a pixel in each frame, for its last
     * column to come in when its part of the voice starts. Those of MAIN.EXE are for 60 frames per second, and the Italian ones for other
     * voices. CheckBriefings() in tests/test_walk.c compares them with the files; BriefingLimit is 0, so it starts with the voice */
    for (i = 0; i < N_LANGUAGES; i++)
    {
        static const s16 speeds[WALK_VOICES][N_STAGE_CONFIGS] = {
            [WALK_VOICES_ENGLISH] = {141, 141, 161, 174, 129, 134, 112, 152, 0, 133, 121},
            [WALK_VOICES_JAPANESE] = {120, 92, 96, 105, 127, 90, 106, 87, 0, 131, 120},
            [WALK_VOICES_FRENCH] = {128, 126, 155, 166, 166, 157, 123, 153, 0, 141, 121},
            [WALK_VOICES_ITALIAN] = {141, 141, 168, 172, 145, 147, 123, 154, 0, 131, 128}};

        memcpy(StageScrollAdj[i], speeds[WalkVoices], sizeof(StageScrollAdj[i]));
    }
    return 0;
}

int WalkInit(const WalkFiles *files)
{
    SafeIndex *before = indexes; /* of the map in use, until LoadAreaMap() */
    static int stage;
    int i;

    indexes = 0;
    if (StageID != stage)
        Misc_fInitial = 0; /* CheckEffects() left only the doors of the other one */
    stage = StageID;
    if (WalkTables(&files->tables) < 0 || CheckArea(&files->area) < 0 || (files->boss.data ? CheckArea(&files->boss) < 0 : StageID == WALK_SHIP))
        return -1;
    MenuState();
    CHOSEN_CHARACTER = character = files->character;
    if (CheckLayout(&files->layout) < 0 || DrawImages(&files->images) < 0 || CheckEvents(&files->events) < 0 ||
        CheckScenes(&files->scenes) < 0 || DrawChart(&files->chart) < 0)
        return -1;
    construction = files->construction;
    water = files->scrolls;
    if (CheckEffects() < 0)
        return -1;
    SetupMotionRegist(MOTcommon);
    InitEngine();
    if (SetupScrolls(&files->scrolls) < 0)
        return -1;
    ResetAllMisc();
    if (Misc_fInitial == 0)
        InitMisc();
    NowStage = STAGE_NUMBER(StageID);
    LoadAreaMap(files->area.data);
    if (files->boss.data)
        load_balma_area_map_(files->boss.data);
    FreeIndexes(before);
    leRestoreEnemyLayout(files->layout.data);
    placed = ((LayoutSaveData *)files->layout.data)->items;
    scenes = files->scenes.data;
    CVAsetup();
    StageEvent = files->events.data;
    WalkRestart();
    return 0;
}

#define SPU_SAMPLES (0x80000 - 0x1010) /* of the memory of the SPU, what is free */

/* That what libsnd takes from the file is inside of it */
static int CheckSound(const MotionFile *file)
{
    const VabHdr *head = file->data;
    const ProgAtr *programs = (const ProgAtr *)(head + 1);
    const u16 *lengths;
    u32 size = VAB_FIXED_METADATA_SIZE, samples = 0, used = 0, i;

    if (file->size < size || head->form != 0x56414270 /* pBAV */ || head->ver < 5 ||
        head->ps > VAB_PROGRAM_ATTRIBUTE_COUNT || head->vs >= VAB_OFFSET_TABLE_ENTRY_COUNT)
        return -1;
    size += head->ps * VAB_TONE_ATTRIBUTE_BYTES_PER_PROGRAM;
    if (file->size < size)
        return -1;
    for (i = 0; i < VAB_PROGRAM_ATTRIBUTE_COUNT; i++)
        used += programs[i].tones != 0;
    lengths = (const u16 *)((const u8 *)head + size) - VAB_OFFSET_TABLE_ENTRY_COUNT;
    for (i = 0; i <= head->vs; i++)
        samples += lengths[i] * 8;
    return used > head->ps || samples > SPU_SAMPLES || samples > file->size - size ? -1 : 0;
}

int WalkSound(const MotionFile *bank)
{
    if (CheckSound(bank) < 0)
        return -1;
    MenuState();
    if (StageSE != 0)
        DisposeSE(StageSE);
    else
        InitSoundEffect(); /* only once: SsStart() would call itself in each interrupt */
    StageSE = SetupSE(bank->data);
    return 0;
}

unsigned WalkStick(int x, int y)
{
    static int held;
    int far = SquareRoot0(x * x + y * y), much;
    unsigned pad = 0;

    held = far > (held ? WALK_DEAD_ZONE : WALK_DEAD_ZONE + 10); /* so that a tremble is not two presses, a dash */
    stick_turn = stick_tilt = 0;
    stick_speed = STICK_ONE;
    stick_used = held;
    if (!held)
        return 0;
    much = (far - WALK_DEAD_ZONE) * STICK_ONE / (WALK_STICK_FULL - WALK_DEAD_ZONE);
    if (much > STICK_ONE)
        much = STICK_ONE;
    stick_turn = x * much / far;
    stick_tilt = y * much / far;
    /* not slower than a third: the legs do not go so slowly either, see PlayMotion() */
    stick_speed = (STICK_ONE + much * 2) / 3;
    /* eight directions of 45 degrees */
    if (abs(x) * 5 > abs(y) * 2)
        pad |= x > 0 ? PADLright : PADLleft;
    if (abs(y) * 5 > abs(x) * 2)
        pad |= y > 0 ? PADLdown : PADLup;
    return pad;
}

/* What WALK_LOCK holds. It is looked for in front, up to LOCK_RANGE and with no wall in between, the nearer and the less
 * to a side the better; and then it is kept up to LOCK_LOST, and for LOCK_BLIND steps behind a wall or a tree */
enum { LOCK_RANGE = 8000, LOCK_LOST = 10000, LOCK_HEIGHT = 3000, LOCK_BLIND = 30,
       LOCK_NEAR = 3500, LOCK_NEAR_BLIND = 90 /* around a corner in the middle of a fight */ };

/* How far it is, or -1 if it cannot be locked */
static int LockDistance(const Humanoid *enemy)
{
    int x = enemy->locate->vx - StagePlayer->locate->vx, z = enemy->locate->vz - StagePlayer->locate->vz;

    if (enemy == StagePlayer || enemy->status == STAT_DEAD || enemy->life <= 0 || (enemy->attribute & ATTR_SUSPEND) ||
        (enemy->type & PAGE_MASK) == PAGE_CIVILIAN || enemy->type == NINKEN || abs(x) > LOCK_LOST || abs(z) > LOCK_LOST ||
        abs(enemy->locate->vy - StagePlayer->locate->vy) > LOCK_HEIGHT)
        return -1;
    return SquareRoot0(x * x + z * z);
}

static int Bearing(const Humanoid *enemy)
{
    return ratan2(StagePlayer->locate->vx - enemy->locate->vx, StagePlayer->locate->vz - enemy->locate->vz);
}

/* As register_character_death() of THINK.C, from head to head */
static int InSight(const Humanoid *enemy)
{
    VECTOR from = *StagePlayer->locate;
    SVECTOR step;
    int x = enemy->locate->vx - from.vx, y = enemy->locate->vy - enemy->height - from.vy + StagePlayer->height;
    int z = enemy->locate->vz - from.vz, count = 1;

    from.vy -= StagePlayer->height;
    while (abs(x) > 100 || abs(y) > 100 || abs(z) > 100)
        x /= 2, y /= 2, z /= 2, count *= 2;
    step.vx = x;
    step.vy = y;
    step.vz = z;
    return GetAreaMapPassage(GlobalAreaMap, &from, &step, count) == 0;
}

/* WALK_LOCK locks when it is pressed, and lets go in the same step that it is released */
static void Lock(unsigned pad)
{
    static unsigned last;
    static int blind; /* steps without seeing it */
    unsigned pressed = pad & ~last;
    int i, best = 0, there = 0;

    last = pad;
    if (!(pad & WALK_LOCK) || VoiceMode != 0 || ActionHalt != ACTION_HALT_NONE ||
        StagePlayer->life <= 0 || CamState.Owner != StagePlayer)
    {
        locked = 0;
        return;
    }
    for (i = 0; i < Humans; i++)
        there |= HumanGroup[i] == locked; /* it could have been freed */
    if (locked != 0)
    {
        int far = there ? LockDistance(locked) : -1;

        blind = far >= 0 && InSight(locked) ? 0 : blind + 1;
        if (far < 0 || far > LOCK_LOST || blind > (far < LOCK_NEAR ? LOCK_NEAR_BLIND : LOCK_BLIND))
            locked = 0;
    }
    if (!(pressed & WALK_LOCK))
        return;
    blind = 0;
    for (i = 0; i < Humans; i++)
    {
        Humanoid *enemy = HumanGroup[i];
        int far = LockDistance(enemy), aside, worse;

        if (far < 0 || far > LOCK_RANGE)
            continue;
        aside = abs(Fold(Bearing(enemy) - StagePlayer->rotate->vy));
        worse = far * (ANGLE_QUADRANT + aside);
        if (aside <= ANGLE_QUADRANT && (locked == 0 || worse < best) && InSight(enemy))
        {
            locked = enemy;
            best = worse;
        }
    }
}

int WalkLocked(void)
{
    int i;

    for (i = 0; i < Humans; i++)
        if (locked != 0 && HumanGroup[i] == locked)
            return i;
    return -1;
}

/* Whether the player does what the stick says, with nothing else under way */
static int Free(void)
{
    int status = StagePlayer->status;

    return status == STAT_NORMAL || status == STAT_ENGAGE || status == STAT_MOVE || status == STAT_CHASE ||
           status == STAT_SQUAT;
}

#define ARROWS (PADLup | PADLdown | PADLleft | PADLright)

static int Within(int turn, int most) { return turn > most ? most : turn < -most ? -most : turn; }

/* Camera() goes behind the player, by where the player looks: here, by camera_yaw. It only comes round behind the player
 * little by little, while running to a side; at once with PADL1, or in what is done against a wall. While there is
 * somebody locked, it is by where that one is, and from higher for who is below. All the rest is as always: how smoothly it goes and the
 * walls. The other cameras of the game are left alone. WALK_CAMERA_FOLLOW comes round behind the player by itself */
static void PlaceCamera(unsigned pad)
{
    enum { FOLLOW = 20, MOST_PITCH = 170, MOST_TURN = 180, BACK = 20 };
    static int looked; /* steps since PADL1 was let go of, down from BACK */
    SVECTOR *rotate = &StagePlayer->model->rotate, before = *rotate;
    int status = StagePlayer->status, mode, follows = WalkCameraMode == WALK_CAMERA_FOLLOW;
    int behind = Fold(rotate->vy - camera_yaw);

    CamPos = CamPosDefault;
    looked = (pad & PADL1) || centre ? BACK : locked != 0 ? 0 : looked - (looked > 0);
    if (CamState.Mode != CMODE_NORMAL || (pad & PADL1) ||
        (!stick_used && ((pad & ARROWS) || (WalkTank && locked == 0))) || status == STAT_KAGI ||
        status == STAT_HANG || status == STAT_STICKON || status == STAT_CEILHANG || status == STAT_DEAD || (centre && locked == 0))
        camera_yaw = rotate->vy;
    else if (locked != 0)
    {
        int pitch = ratan2(locked->locate->vy - StagePlayer->locate->vy, LockDistance(locked)) / 2;
        int turn = Fold(Bearing(locked) - camera_yaw); /* not all at once, when it locks or that one goes by */
        int most = centre ? ANGLE_HALF : MOST_TURN;

        camera_yaw += turn > most ? most : turn < -most ? -most : turn;
        if (pitch > 0) /* for who is above it would go down, into the floor, and see that one worse */
            rotate->vx += pitch > MOST_PITCH ? MOST_PITCH : pitch;
    }
    else if (steering) /* by the stick, not by the player: it follows the camera, and they would drift together */
    {
        if (follows) /* not when the player comes towards it: it would whip round */
            camera_yaw += abs(ratan2(stick_turn, -stick_tilt)) < 3 * ANGLE_QUADRANT / 2 ? Within(behind / 8, 40) : 0;
        else
            camera_yaw += FOLLOW * stick_turn / STICK_ONE;
    }
    else if (follows && Free())
        camera_yaw += Within(behind / 10, 60);
    /* What is left to go is halved so many times in each step. The PS1 has 4, and 2 for where it looks, as there the player
     * only runs away from it; going around somebody, or towards it, it would be left behind, with the player out of the
     * screen */
    pnt.div = locked != 0 ? 1 : stick_tilt > 0 ? 2 : 4;
    ref.div = pnt.div < 4 ? 1 : 2;
    /* and how much faster it can go than in the last step. Left behind, it would cut across over the player when somebody locked
     * goes by, and turn all at once: MOST_TURN is what makes it smooth */
    pnt.ac = ref.ac = locked != 0 ? 250 : pnt.div < 4 ? 60 : 14;
    if (looked > 0) /* it comes back behind the player at once */
    {
        pnt.div = 2;
        pnt.ac = 250;
        ref.div = 1;
        ref.ac = 250;
    }
    rotate->vy = camera_yaw;
    if (CamState.Owner == StagePlayer) /* what it has is of the last step */
        StagePlayer->pad.data = StagePlayer->pad.data & ~PADL1 | pad & PADL1;
    mode = CamState.Mode;
    Camera();
    if (CamState.Mode != mode) /* it only had changed to look around, or back */
        Camera();
    *rotate = before;
}

/* Where the stick, or that direction of the D-pad, points on the ground, as Humanoid.rotate: from the camera, with somebody
 * locked or not; and with the D-pad alone from the player, as in the PS1 */
static int Heading(unsigned pad)
{
    int x = stick_turn, y = stick_tilt;
    int ahead = stick_used ? ratan2(ViewInfo.vpx - ViewInfo.vrx, ViewInfo.vpz - ViewInfo.vrz) : StagePlayer->rotate->vy;

    if (!stick_used)
    {
        x = (pad & PADLright ? 1 : 0) - (pad & PADLleft ? 1 : 0);
        y = (pad & PADLdown ? 1 : 0) - (pad & PADLup ? 1 : 0);
    }
    else if (locked != 0) /* up is towards that one, and not only almost, unless the camera is still far from it */
    {
        int off = Fold(Bearing(locked) - ahead), rest = ANGLE_QUADRANT - abs(off);

        ahead += abs(off) <= ANGLE_QUADRANT / 2 ? off : rest <= 0 ? 0 : off > 0 ? rest : -rest;
    }
    return x == 0 && y == 0 ? ahead : ahead + ratan2(x, -y);
}

/* The direction of the D-pad that is nearest to it, for the player */
static unsigned Side(int yaw)
{
    int aside = Fold(yaw - StagePlayer->rotate->vy);

    return abs(aside) <= ANGLE_QUADRANT / 2       ? PADLup
           : abs(aside) >= 3 * ANGLE_QUADRANT / 2 ? PADLdown
           : aside > 0                            ? PADLright
                                                  : PADLleft;
}

/* Turns the player there, fast at first and smoothly at the end */
static void Turn(int yaw)
{
    enum { MOST = 300 };
    int turn = Fold(yaw - StagePlayer->rotate->vy);

    turn = (turn + (turn > 0 ? 2 : -2)) / 3;
    StagePlayer->rotate->vy += turn > MOST ? MOST : turn < -MOST ? -MOST : turn;
}

/* Along a wall, what is left of the stick once what goes into it is taken away: the game stops the player there, and then the
 * player would not start again. The walls go along x or z, and the game looks for them in the four corners around the player.
 * It pushes the player away each time, so they are looked for a little farther and for some steps after touching one. Right
 * against it, or into a corner, the player pushes slowly. Returns if it is something to climb, which the game does by itself */
static int AtWall(void)
{
    enum { LASTS = 8, LEAST = FIXED_ONE * 3 / 8 }; /* 22 degrees, as WALL_DIRECTION_LIMIT of HUMAN.C */
    static int touched, along_z; /* the way past a corner, -1 before choosing it */
    Humanoid *human = StagePlayer;
    int x = -rsin(go_yaw), z = -rcos(go_yaw), corners, left;
    MapVector near;

    touched = human->attribute & ATTR_WALL ? LASTS : touched - (touched > 0);
    if ((human->attribute & ATTR_LEDGE) && abs(Fold(go_yaw - human->rotate->vy)) <= ANGLE_QUADRANT)
        return 1;
    if (touched == 0)
        along_z = -1;
    if (touched == 0 || (human->status != STAT_MOVE && human->status != STAT_CHASE && human->status != STAT_SQUAT))
        return 0;
    GetAreaMapVector(GlobalAreaMap, &near, human->locate, human->width * 5 / 4, AREA_LEVEL_STEP_DOWN);
    corners = near.vector; /* 1: -x -z, 2: +x -z, 4: -x +z, 8: +x +z */
    if (corners == (x < 0 ? 1 : 2) << (z < 0 ? 0 : 2)) /* only the one ahead: past it */
    {
        if (locked == 0 || along_z < 0) /* going around somebody it would change all the time */
            along_z = abs(x) < abs(z);
        along_z ? (x = 0) : (z = 0);
    }
    if ((corners & (x < 0 ? 5 : 10)) == (x < 0 ? 5 : 10))
        x = 0;
    if ((corners & (z < 0 ? 3 : 12)) == (z < 0 ? 3 : 12))
        z = 0;
    left = SquareRoot0(x * x + z * z);
    if (left >= FIXED_ONE - 8) /* nothing was taken, but for the rounding */
        return 0;
    if (locked != 0 && human->status != STAT_SQUAT) /* pushing against it the game would shake the player */
    {
        touched = LASTS;
        go_yaw = ratan2(-x, -z);
    }
    else if (left < LEAST)
        left = LEAST;
    else
        go_yaw = ratan2(-x, -z);
    go_speed = go_speed * left / FIXED_ONE;
    return 0;
}

enum { SNAP = 700 }; /* what the player turns in a step at most, with somebody locked */
/* With somebody locked: ahead, to the sides and back. With nobody it is 152, see FASTER, and in the game 122 */
enum { RUN = 124, ASIDE = 102, AWAY = 95 };

/* Turns the player to who is locked, up to that much, and with the player the blow that is under way */
static void Aim(int most)
{
    Humanoid *human = StagePlayer;
    int turn = Fold(Bearing(locked) - human->rotate->vy), x = human->vector.vx, z = human->vector.vz;

    turn = turn > most ? most : turn < -most ? -most : turn;
    human->rotate->vy += turn;
    human->vector.vx = (x * rcos(turn) + z * rsin(turn)) / FIXED_ONE;
    human->vector.vz = (z * rcos(turn) - x * rsin(turn)) / FIXED_ONE;
}

/* The step of the player on foot with somebody locked: go_yaw is where to. Ahead is towards that one, where it
 * stops at arm's length, NEAR; to a side it goes around, always as far as when it started. It goes slower to the
 * sides, straight when it is almost straight, and stops at once. Returns if there is something to climb, which the game does by itself */
static int MoveAround(void)
{
    enum { NEAR = 850, BRAKE = 3, SPIN = 14, ALMOST = 228 /* 20 degrees */ };
    enum { TURNS = 5, LASTS = 6 }; /* of 4096 in a step, and steps, as who is locked does not walk evenly */
    static int lasts;
    Humanoid *human = StagePlayer;
    int far = LockDistance(locked), bearing = Bearing(locked), ahead = 0, aside = 0, x = 0, z = 0;
    int before = human->rotate->vy, turned;

    if (steering)
    {
        int way = Fold(go_yaw - bearing), speed = RUN * stick_speed / STICK_ONE, most;

        way = abs(way) < ALMOST ? 0 : abs(way) > ANGLE_HALF - ALMOST ? ANGLE_HALF : way;
        ahead = speed * rcos(way) / FIXED_ONE;
        aside = speed * rsin(way) / FIXED_ONE;
        aside = aside * ASIDE / RUN;
        if (ahead < 0)
            ahead = ahead * AWAY / RUN;
        if (abs(way) < ANGLE_QUADRANT * 5 / 6 || abs(way) > ANGLE_QUADRANT * 7 / 6 || orbit == 0)
            orbit = far;
        else
        {
            if (human->attribute & (ATTR_WALL | ATTR_PUSH)) /* do not pull against what is in the way */
                orbit += (far - orbit) / 4;
            ahead = (far - orbit) / 4;
            ahead = ahead > 24 ? 24 : ahead < -24 ? -24 : ahead;
        }
        most = (far - NEAR) / BRAKE;
        if (most < 0 && abs(way) < ANGLE_QUADRANT / 2) /* straight ahead it stands its ground; to a side it makes room */
            most = 0;
        if (ahead > most)
            ahead = most;
        speed = (far > NEAR ? far : NEAR) / SPIN;
        aside = aside > speed ? speed : aside < -speed ? -speed : aside;
        x = -(rsin(bearing) * ahead + rcos(bearing) * aside) / FIXED_ONE;
        z = -(rcos(bearing) * ahead - rsin(bearing) * aside) / FIXED_ONE;
        go_speed = SquareRoot0(x * x + z * z);
        if (go_speed > 0)
            go_yaw = ratan2(-x, -z);
        if (AtWall())
            return 1;
        x = -rsin(go_yaw) * go_speed / FIXED_ONE;
        z = -rcos(go_yaw) * go_speed / FIXED_ONE;
    }
    else
        orbit = 0;
    Aim(SNAP);
    face_yaw = human->rotate->vy;
    turned = Fold(face_yaw - before);
    lasts = steering ? 0 : abs(turned) >= TURNS ? LASTS : lasts - (lasts > 0);
    if (abs(turned) >= TURNS)
        turning = turned > 0 ? 1 : -1;
    if (lasts == 0)
        turning = 0;
    human->vector.vx = move_x = x;
    human->vector.vz = move_z = z;
    return 0;
}

/* A blow in the middle of a dash cuts it short; if it is pressed too soon, a little later. Ahead the game already
 * has its own, the lunge, at the start */
static unsigned Cancel(unsigned pad)
{
    enum { OPENS = 6, LUNGE = 10 }; /* steps of the dash */
    static int wanted, held;
    MotionManager *motion = StagePlayer->motion;
    int pressed = (pad & PADRleft) && !held;

    held = (pad & PADRleft) != 0;
    if (locked == 0 || !Dashing(motion->mid) || StagePlayer->status != STAT_CHASE ||
        (motion->mid == MOT_CHASE_DASH_FWD && motion->count <= LUNGE))
    {
        wanted = 0;
        return pad;
    }
    wanted |= pressed;
    if (!wanted || motion->count < OPENS)
        return pad & ~PADRleft;
    wanted = dash_lasts = 0;
    SetNowMotion(StagePlayer, MOT_ENGAGE_STANCE, MOTION_MOVE_APPLY);
    return pad | PADRleft;
}

/* Which legs, with somebody locked: ahead, or stepping back, with which the game parries.
 * A blow is to the side of the stick, but never backwards: there it would be for who is behind */
static unsigned Legs(unsigned pad)
{
    static unsigned legs = PADLup;
    static int held;
    int way = Fold(go_yaw - Bearing(locked)), struck = (pad & PADRleft) && !held;
    /* from just behind the sides, so that the hips hardly turn */
    int from = ANGLE_QUADRANT + 80;
    unsigned now = abs(way) > from + (legs == PADLdown ? -20 : 20) ? PADLdown : PADLup;

    held = (pad & PADRleft) != 0;
    if (now != legs) /* from one to the other and back is not the stick twice to a side */
        StagePlayer->pad.stream[0] = 0;
    legs = now;
    if (struck)
        return abs(abs(way) - ANGLE_QUADRANT) < ANGLE_QUADRANT / 2 ? way > 0 ? PADLright : PADLleft : PADLup;
    return legs;
}

/* The directions as the game understands them. For it the D-pad runs ahead, steps back and turns; with the stick it only
 * gets to run ahead, and Steer() does the rest. The jumps and the blows do have sides */
static unsigned Translate(unsigned pad, int tapping)
{
    static unsigned before;
    int status = StagePlayer->status, begins = (pad & ~before & (PADRleft | PADRdown | PADRright)) != 0; /* a blow or a jump, which have sides */

    before = pad;
    steering = 0;
    if (guarding && !tapping && !begins && !(pad & PADL1) && Free() && OnFoot(StagePlayer->motion->mid))
        return pad & ~ARROWS; /* who guards stands still */
    if (!stick_used || !(pad & ARROWS) || tapping || (pad & PADL1) || VoiceMode != 0 || ActionHalt != ACTION_HALT_NONE)
        return pad;
    go_yaw = Heading(pad);
    if (status == STAT_JUMP || status == STAT_ATTACK)
        return (pad & ~ARROWS) | Side(go_yaw);
    /* getting out of the water it goes straight on: turned halfway by the stick, it went back into it */
    steering = Free() || (status == STAT_SWIM && StagePlayer->motion->mid != MOT_SWIM_EXIT);
    if (steering && locked != 0 && OnFoot(StagePlayer->motion->mid))
        return (pad & ~ARROWS) | Legs(pad);
    return steering ? (pad & ~ARROWS) | PADLup : pad;
}

/* Turns and moves the player as far as the stick is. Who is locked has nothing to do with it: that is only for the camera */
static void Steer(unsigned pad)
{
    static int steered; /* so its speed has to be put back when the D-pad goes on */
    Humanoid *human = StagePlayer;
    int mid = human->motion->mid;
    const StickMove *move = FindMove(mid);
    int moving = move != 0 && (pad & move->held) && !(pad & PADL1), was = steered, wall;

    human->turn = stick_turn != 0 && (pad & (PADLleft | PADLright)) ? full_turn * abs(stick_turn) / STICK_ONE : full_turn;
    steered = steering;
    go_speed = stick_speed;
    engaged = locked != 0 && LockDistance(locked) >= 0 && (steering || !(pad & ARROWS)) && !(pad & PADL1) &&
              ActionHalt == ACTION_HALT_NONE && VoiceMode == 0 && !(human->attribute & ATTR_HIT) && OnFoot(mid);
    if (engaged)
    {
        engaged = !MoveAround();
        if (engaged && (pad & PADRleft))
            Aim(SNAP);
        return;
    }
    move_x = move_z = orbit = turning = 0;
    if (locked != 0 && human->status == STAT_ATTACK && mid <= MOT_ATTACK_LUNGE && human->motion->count < 4 &&
        LockDistance(locked) >= 0)
        Aim(SNAP);
    if (ActionHalt != ACTION_HALT_NONE || (human->attribute & ATTR_HIT))
        return;
    wall = steering && AtWall();
    if (steering && !wall)
    {
        int aside;

        if (move != 0 || mid == MOT_NORMAL || mid == MOT_ENGAGE_STANCE || mid == MOT_SQUAT || human->status == STAT_SWIM)
            Turn(go_yaw);
        aside = Fold(go_yaw - human->rotate->vy);
        if (abs(aside) >= ANGLE_QUADRANT) /* it turns round first */
            go_speed = 0;
        else if (abs(aside) > ANGLE_QUADRANT / 2)
            go_speed = go_speed * rcos(aside) / FIXED_ONE;
    }
    if (moving && (steering || was) && !wall)
        MoveHumanoid(human, human->motion->motion->orderspd, human->motion->motion->sidespd);
}

/* ControlAllHumanoid(), where all the damage is done. shortcut: lets it take from a life that no blow
 * can finish, instead of changing each of the places of MOTION.C that do it */
static void ControlEverybody(void)
{
    short (*ControlAll)(void) = WalkTrial ? TrialControlAllHumanoid : ControlAllHumanoid;
    enum { PLENTY = 30000 };
    Humanoid *human = StagePlayer;
    short most = human->lifemax;
    int i;

    if (!WalkInvincible || human->life <= 0)
    {
        ControlAll();
        return;
    }
    human->life = human->lifemax = PLENTY;
    ControlAll();
    human->lifemax = most;
    if (human->life > 0)
        human->life = most;
    for (i = 0; i < nLifeBar; i++)
        if (LifeBar[i].target == human)
            LifeBar[i].life = LifeBar[i].max = most;
}

/* The cross with WALK_LOCK and a direction, with that and the stick at rest, which is backwards, or the
 * stick pushed twice to the same side; WALK_LOCK and down jump backwards instead. The dashes: quickly there, back and there again,
 * for the game to do its dash. The direction has to be seen as released before, if it was already pressed. Each press of the
 * cross is one dash or one jump, whatever happens to the other buttons until it is let go. *tapping: they are its own */
static unsigned Dash(unsigned pad, int *tapping)
{
    enum { DONE = 4, TWICE = 5 /* steps, as in PADCMD.C */ };
    static unsigned way, before; /* and what was pressed in the last step */
    static int step, cross, taken, since, pushed, late;
    unsigned arrows = pad & ARROWS;
    int busy = StagePlayer->motion->mid == MOT_ENGAGE || StagePlayer->status == STAT_DAMAGE, pressed, jump, back;

    /* the game does nothing until a parry or a blow taken ends, and then it would jump, if the cross is still pressed */
    late |= busy && (pad & PADRdown) && !cross;
    late &= (pad & WALK_LOCK) && StagePlayer->life > 0;
    if (late && !busy)
        late = cross = 0, pad |= PADRdown;
    pressed = (pad & PADRdown) && !cross && (pad & WALK_LOCK);
    back = (pad & PADRdown) && !cross && (pad & WALK_LOCK) && StagePlayer->status != STAT_SQUAT &&
               (arrows == 0 || (stick_used ? stick_tilt > abs(stick_turn) : arrows == PADLdown));

    jump = back && arrows != 0;
    cross = (pad & PADRdown) != 0;
    if (!cross)
        taken = 0;
    if (dash_lasts > 0)
        dash_lasts = Dashing(StagePlayer->motion->mid) ? 1 : dash_lasts - 1;
    since++;
    if (stick_used && arrows != 0 && before == 0 && way == 0 && !looking)
    {
        int to = ratan2(stick_turn, -stick_tilt), same = abs(Fold(to - pushed)) <= ANGLE_QUADRANT / 2;

        if (since <= TWICE && same && !(pad & (PADRdown | PADRleft)))
            pressed = 1;
        else if (since <= TWICE && !same) /* for the game any side is ahead: it would be a dash too */
            StagePlayer->pad.stream[0] = 0;
        since = 0;
        pushed = to;
    }
    if ((back || (pressed && arrows != 0)) && Free())
    {
        taken = cross;
        if (way == 0 && !Dashing(StagePlayer->motion->mid))
        {
            if (locked != 0)
                StagePlayer->rotate->vy = Bearing(locked);
            dash_yaw = arrows != 0 ? Heading(pad) : StagePlayer->rotate->vy + ANGLE_HALF;
            if (back && arrows != 0 && locked == 0)
                StagePlayer->rotate->vy = dash_yaw + ANGLE_HALF;
            if (jump) /* the one of the game with down and the cross; and that down is not the second one of a dash */
            {
                StagePlayer->pad.stream[0] = 0;
                before = arrows;
                *tapping = 1;
                return (pad & ~ARROWS) | PADLdown;
            }
            dash_aside = -1;
            dash_lasts = 2 * DONE;
            way = back ? PADLdown : Side(dash_yaw);
            step = before != 0 || pivoting ? 0 : 1; /* let go first */
        }
    }
    if (taken)
        pad &= ~PADRdown;
    *tapping = way != 0;
    if (way != 0)
    {
        arrows = step == 1 || step == 3 ? way : 0;
        if (++step == DONE)
            way = 0;
    }
    before = arrows;
    return (pad & ~ARROWS) | arrows;
}

/* Another cross in the air with the stick ahead: a second jump, once until the player lands. It is that of WALK_LOCK and down, but ahead,
 * and drawn from its end to its start. Against a wall the cross is the one of the game, that bounces */
static unsigned JumpAgain(unsigned pad)
{
    enum { AHEAD = 100 /* as there */ };
    static int jumped, taken;
    static unsigned before;
    Humanoid *human = StagePlayer;
    int pressed = (pad & ~before & PADRdown) != 0, mid = human->motion->mid;
    MapVector near;

    before = pad;
    if (!(pad & PADRdown))
        taken = 0;
    if (mid != MOT_JUMP_BACK)
        flipping = 0;
    if (human->status != STAT_JUMP)
        jumped = 0;
    else if (pressed && !jumped && mid != MOT_JUMP_WALLKICK && human->life > 0 && VoiceMode == 0 && ActionHalt == ACTION_HALT_NONE &&
             !(human->attribute & ATTR_HIT) && (pad & ARROWS) && !looking && abs(Fold(Heading(pad) - human->rotate->vy)) <= ANGLE_QUADRANT / 2)
    {
        GetAreaMapVector(GlobalAreaMap, &near, human->locate, human->width + 300, AREA_LEVEL_DEFAULT); /* as ActJUMP() */
        if (near.vector == 0)
        {
            jumped = taken = 1;
            SetNowMotion(human, MOT_JUMP_BACK, MOTION_MOVE_NONE);
            flipping = 1;
            MoveHumanoid(human, AHEAD, 0);
            Sound(human, SE_JUMP_MOVE);
        }
    }
    return taken ? pad & ~PADRdown : pad;
}

extern u8 Anakon;
/* What PadProc() of PADCMD.C sends to the motor of the pad, twice per step as there; 0 to 255 */
int WalkRumble(void)
{
    int in = PadArrange.attack - PadArrange.time, out = in + PadArrange.release;

    if (!Anakon || ActionHalt != ACTION_HALT_NONE || out <= 0)
        return 0;
    PadArrange.time += 2;
    return in > 0 ? PadArrange.pow : PadArrange.pow * out / PadArrange.release;
}

/* The order of START.C */
void WalkStep(unsigned pad)
{
    TPadPort *port = &PadPort[0][0];
    static unsigned before;
    u16 buttons;
    int tapping;

    centre = (pad & ~before & WALK_CENTER) != 0;
    guarding = (pad & WALK_GUARD) != 0;
    SkipFrame = 0; /* the screens and the pause leave it for EndDrawing() */
    Lock(pad);
    looking = (pad & WALK_LOCK) && (before & WALK_LOCK ? looking : locked == 0);
    before = pad;
    if (WalkTank && locked == 0) /* the stick is only the D-pad */
    {
        stick_used = stick_turn = stick_tilt = 0;
        stick_speed = STICK_ONE;
    }
    pad = Dash(pad, &tapping);
    if (looking && !tapping && dash_lasts == 0)
        pad |= PADL1;
    pad = JumpAgain(Cancel(pad));
    buttons = Translate(pad, tapping);
    port->active = 1;
    port->button = buttons;
    port->x = buttons & PADLright ? 45 : buttons & PADLleft ? -45 : 0; /* as ComPad() */
    port->y = buttons & PADLdown ? 45 : buttons & PADLup ? -45 : 0;
    if (stick_turn != 0 || stick_tilt != 0) /* to look around */
    {
        port->x = 45 * stick_turn / STICK_ONE;
        port->y = 45 * stick_tilt / STICK_ONE;
    }
    if (WalkInvertCamera) /* only CameraDirection() reads it */
        port->y = -port->y;
    if (!WalkTrial)
        switch (StageSequence()) /* these screens go on to another program */
    {
    case STAGE_SEQUENCE_COMPLETE:
        StageEndScreen();
        break;
    case STAGE_SEQUENCE_GAME_OVER:
        game_over_screen_();
        break;
    }
    if (WalkLocked() < 0) /* a scene can have freed it */
        locked = 0;
    ComputeAllConflict();
    StartDrawing();
    PlaceCamera(buttons);
    Steer(buttons);
    pivoting = turning && !tapping && !(buttons & (ARROWS | PADRup | PADRright | PADRdown | PADRleft));
    if (pivoting)
    {
        /* the game has steps for it. Twice to a side would be a dash */
        port->button |= turning > 0 ? PADLright : PADLleft;
        StagePlayer->pad.stream[0] = 0;
    }
    if (engaged) /* MoveAround() has already turned the player */
        StagePlayer->turn = 0;
    bank[0] = StagePlayer->locate->vx;
    bank[1] = StagePlayer->locate->vz;
    bank[2] = StagePlayer->rotate->vy;
    bank[3] = StagePlayer->locate->vy;
    ControlEverybody();
    if (!WalkTrial)
        ActivateHumans();
    Burn();
    DrawEffect();
    DoItemProc();
    if (!WalkTrial) /* RunTrialMission() does what is left */
    {
        DoInfoViewProc();
        DoMiscProc();
    }
    draw_visible_characters_(); /* the trails of the swords */
}

/* What is around the player, from the map of what can be stepped on, with the north of the map of the game. It does not show the enemies,
 * as neither does that one. The squares are of the world, so that nothing trembles while the player moves, and each one is kept until it is
 * looked at again: those that come into view first, and then all of them in turn, as they depend on how high the player is */
void WalkRadar(u8 lcd[WALK_LCD_BYTES])
{
    enum { SQUARE = 400, WIDE = 48, HIGH = 32, COLUMNS = WIDE + 2, ROWS = HIGH + 2, /* with those around, for the edges */
           EACH = 48 /* squares looked at in each call */, LEDGE = 350, FAR = 1 << 20 };
    enum { UNKNOWN, FLOOR, WATER, CLOSED };
    typedef struct { int x, y; s16 level; u8 kind; } Square;
    static Square squares[ROWS][COLUMNS];
    static int turn, from; /* the height that it is seen from */
    static const u8 marks[2][3] = {{2, 7, 5}, {7, 3, 1}}; /* ahead, and ahead and to the right */
    AreaNodeType *area = FieldArea;
    NodeIndexType *index = FieldIndex;
    MapAttribute attribute = FieldAttrib;
    long last = AreaMapLastY;
    int rotation = MapPlacement[StageID].rotation, sine = rsin(rotation) / FIXED_ONE, cosine = rcos(rotation) / FIXED_ONE;
    int at_x, at_z, left, top;
    int looked = 0, pass, i, k, x, y, way;

    if (StagePlayer == 0) /* the preview of the editor. In a console what is at 0 can be read, and it is not what it should */
        return;
    at_x = StagePlayer->locate->vx, at_z = StagePlayer->locate->vz;
    left = (at_x * cosine + at_z * sine + FAR * SQUARE) / SQUARE - COLUMNS / 2; /* and FAR more */
    top = (at_x * sine - at_z * cosine + FAR * SQUARE) / SQUARE - ROWS / 2;

    if (!surveyed)
        memset(squares, 0, sizeof(squares));
    if (StagePlayer->map.level != LEVEL_NONE)
        from = StagePlayer->map.level;
    else if (!surveyed)
        from = StagePlayer->locate->vy;
    surveyed = 1;
    for (pass = 0; pass < 2; pass++)
        for (i = 0; i < ROWS * COLUMNS && looked < EACH; i++)
        {
            int n = pass ? turn = (turn + 1) % (ROWS * COLUMNS) : i, closed = 0, wet = 0;
            Square *square;

            x = left + n % COLUMNS, y = top + n / COLUMNS;
            square = &squares[y % ROWS][x % COLUMNS];
            if (!pass && square->kind != UNKNOWN && square->x == x && square->y == y)
                continue;
            looked++;
            square->x = x, square->y = y;
            for (k = 0; k < 4; k++) /* a wall can be thinner than a square */
            {
                int to_x = (x - FAR) * SQUARE + SQUARE / 4 + k % 2 * SQUARE / 2, to_y = (y - FAR) * SQUARE + SQUARE / 4 + k / 2 * SQUARE / 2;
                long level = GetAreaMapLevel(GlobalAreaMap, to_x * cosine + to_y * sine, from, to_x * sine - to_y * cosine, AREA_LEVEL_STEP_DOWN);

                if (level == LEVEL_NONE || (FieldAttrib & MAP_DEATH))
                    closed++;
                else
                    square->level = level, wet += (FieldAttrib & (MAP_WATER | MAP_WOOD)) != 0; /* that of wood is on what is shallow */
            }
            square->kind = closed >= 2 ? CLOSED : wet >= 2 ? WATER : FLOOR;
        }
    FieldArea = area;
    FieldIndex = index;
    FieldAttrib = attribute;
    AreaMapLastY = last;
    if (lcd == 0)
        return;
    memset(lcd, 0, WALK_LCD_BYTES);
    for (i = 0; i < HIGH * WIDE; i++)
    {
        static const s8 beside[4][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
        const Square *square;
        int on = 0;

        x = left + 1 + i % WIDE, y = top + 1 + i / WIDE;
        square = &squares[y % ROWS][x % COLUMNS];
        for (k = 0; k < 4 && square->kind != UNKNOWN; k++)
        {
            const Square *other = &squares[(y + beside[k][1]) % ROWS][(x + beside[k][0]) % COLUMNS];

            if (other->kind != UNKNOWN && other->kind != CLOSED)
                on |= square->kind == CLOSED || other->level - square->level > LEDGE; /* the higher side has the line */
        }
        if (square->kind == CLOSED)
            on |= (x + y) % 4 == 0;
        else if (square->kind == WATER)
            on |= y % 3 == 0 && (x + y / 3 * 2) % 4 < 2;
        if (on)
            lcd[i / 8] |= 0x80 >> i % 8;
    }
    /* the player blinks, with nothing around: one of eight ways */
    x = -rsin(StagePlayer->rotate->vy), y = -rcos(StagePlayer->rotate->vy);
    way = (ratan2(x * cosine + y * sine, -(x * sine - y * cosine)) + ANGLE_FULL + ANGLE_FULL / 16) % ANGLE_FULL / (ANGLE_FULL / 8);
    for (y = -2; y <= 2; y++)
        for (x = -2; x <= 2; x++)
        {
            int to_x = x, to_y = y, bit = (HIGH / 2 + y) * WIDE + WIDE / 2 + x;

            for (k = 0; k < way / 2; k++) /* back to where the mark is drawn */
            {
                int was = to_x;

                to_x = to_y, to_y = -was;
            }
            lcd[bit / 8] &= ~(0x80 >> bit % 8);
            if (abs(x) < 2 && abs(y) < 2 && GameClock % 30 < 20 && (marks[way & 1][to_y + 1] >> (1 - to_x) & 1))
                lcd[bit / 8] |= 0x80 >> bit % 8;
        }
}

const int *WalkPosition(void) { return StagePlayer != 0 ? (const int *)StagePlayer->locate : 0; }
int WalkAngle(void) { return StagePlayer->rotate->vy; }
int WalkMotion(void) { return StagePlayer->motion->mid; }
int WalkLife(void) { return StagePlayer->life; }

const void *WalkCamera(int eye[3])
{
    eye[0] = ViewInfo.vpx;
    eye[1] = ViewInfo.vpy;
    eye[2] = ViewInfo.vpz;
    return &GsWSMATRIX;
}

static Humanoid *shown;

const WalkModel *WalkCharacter(int number, unsigned *hidden)
{
    int i;

    if (number >= VISIBLE_ENEMIES_)
        return 0;
    /* The player goes before the bosses, as not everybody may fit */
    for (i = 0; i < VISIBLE_ENEMIES_ && VISIBLE_CHARACTERS_ON_STAGE_[i] != StagePlayer; i++)
        ;
    if (i < VISIBLE_ENEMIES_ && number <= i)
        number = number == 0 ? i : number - 1;
    shown = VISIBLE_CHARACTERS_ON_STAGE_[number];
    *hidden = 0;
    for (i = 0; i < shown->model->n; i++)
        if ((shown->model->attribute | shown->model->object[i]->attribute) & MODEL_ATTR_HIDDEN)
            *hidden |= 1u << i;
    return (const WalkModel *)shown->model->object[0]->object.tmd;
}

int WalkWater(int *level)
{
    int mid = shown->motion->mid;

    *level = shown->locate->vy;
    return shown->status == STAT_SWIM && (mid == MOT_SWIM || mid == MOT_SWIM_STROKE || mid == MOT_SWIM_EXIT);
}

const void *WalkMatrix(int piece)
{
    return piece < 0 ? &shown->model->locate.coord : &shown->model->object[piece]->locate.coord;
}

const WalkModel *WalkWeapon(int number, int *piece, const void **matrix)
{
    OrnamentType *weapon = shown->weapon[number ? WEAPON_SLOT_ACTIVE_1 : WEAPON_SLOT_ACTIVE_0];

    if (weapon == 0)
        return 0;
    for (*piece = 0; weapon->locate.super != &shown->model->object[*piece]->locate; ++*piece)
        ;
    *matrix = &weapon->locate.coord;
    return (const WalkModel *)weapon->object.tmd;
}
