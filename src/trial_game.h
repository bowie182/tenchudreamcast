/* Included, after game.h, before every file of TRIAL.EXE, the mission editor: what the port does instead of them. The rest that they call is
 * that of MAIN.EXE, or in trial.c. CMakeLists.txt and Makefile define TRIAL_... for those that need more than the others. */
#define FileRead TrialFileRead
#define vsize TrialSize
#define vrealloc TrialRealloc
#define SetupTelop TrialSetupTelop
#define SetupTrialColoredTelop TrialSetupColoredTelop
#define draw_telop_line_ TrialDrawTelop
#define telop_text_width_ TrialTelopWidth
#define StoreImage TrialStoreImage
#define SetDispMask TrialDisplay
#define Krom2RawAdd2 TrialGlyphAt
#define GetTIMpackInfo TrialPackInfo
#define Sound TrialSound
#define SoundEx TrialSoundEx
#define SetupSoundEffect TrialSetupSoundEffect
#define SetupAppearance TrialSetupAppearance
#define _PlayMusic TrialPlayMusic
#define InitializeImage TrialInitializeImage
#define UpdateOrnament TrialUpdateOrnament
#define LoadModel TrialLoadModel
#define DrawModel TrialDrawTile /* the only ones they draw */
#ifndef TRIAL_TEXT /* the keyboard itself */
#define ShowTrialTextEntry TrialShowTextEntry
#endif
#ifndef TRIAL_REPLACED /* the files that have these too */
#define SortTrialSpritePrimitive TrialSortSprite
#define ValidateTrialEditorMap TrialValidateMap
#endif

/* HUMAN.C and THINK.C are other than those of MAIN.EXE: nobody calls for help, patrols wait and look around, and there are people to escort */
#define KillHumanoid TrialKillHumanoid
#define SetupTraceLine TrialSetupTraceLine
#define SetupThinkFunction TrialSetupThinkFunction
#if defined(TRIAL_HUMAN) || defined(TRIAL_THINK)
#undef Sound
#undef SoundEx
#undef DrawModel
#undef LoadModel
#undef UpdateOrnament
#define ControlTraceLine TrialControlTraceLine
#define SearchTarget TrialSearchTarget
#define StateTransition TrialStateTransition
#define register_character_death TrialRegisterDeath
#endif
#ifdef TRIAL_HUMAN
#define ControlAllHumanoid TrialControlAllHumanoid
#define ControlHumanoid TrialControlHumanoid
#define CreateHumanoid TrialCreateHumanoid
#define DefaultActionHumanoid TrialDefaultActionHumanoid
#define draw_visible_characters_ TrialDrawVisible
#define GetDirection TrialGetDirection
#define GetHumanoid TrialGetHumanoid
#define GetMoveSpeed TrialGetMoveSpeed
#define GetNearestHumanoid TrialGetNearestHumanoid
#define GetTargetDistance TrialGetTargetDistance
#define is_humanoid_on_stage_ TrialIsHumanoidOnStage
#define MoveHumanoid TrialMoveHumanoid
#endif
#ifdef TRIAL_THINK
#pragma weak AttackActionCount /* these are one with those of MAIN.EXE, which others look at */
#pragma weak EmergencyNotice
#pragma weak StrainRatio
#define ThinkDB TrialThinkDB
#define EngageLevel TrialEngageLevel
#define ChasetoTarget TrialChasetoTarget
#define GotoPosition TrialGotoPosition
#define reset_alert_duration TrialResetAlertDuration
#define think_alarm_reaction_ TrialThinkAlarmReaction
#define Think1chase TrialThink1chase
#define Think1ninja TrialThink1ninja
#define Think1random TrialThink1random
#define Think1sleep TrialThink1sleep
#define Think1target TrialThink1target
#define Think1trace TrialThink1trace
#define Think1watch TrialThink1watch
#define Think2confirm TrialThink2confirm
#define Think2contact TrialThink2contact
#define Think3area TrialThink3area
#define Think3attack TrialThink3attack
#define Think3callaid TrialThink3callaid
#define Think3chase TrialThink3chase
#define Think3escape TrialThink3escape
#define Think3firstattack TrialThink3firstattack
#define Think3hitaway TrialThink3hitaway
#define Think4abandon TrialThink4abandon
#define Think4chase TrialThink4chase
#define Think4contact TrialThink4contact
#define ThinkBasicHuman1 TrialThinkBasicHuman1
#define ThinkBasicHuman2 TrialThinkBasicHuman2
#define ThinkBasicNone TrialThinkBasicNone
#endif

#ifdef TRIAL_MISSION /* RunTrialMission.c: WalkStep() does all of a frame but the signs over it, in the place of the first one */
#define PadProc TrialNothing
#define ComputeAllConflict TrialNothing1
#define Camera TrialNothing2
#define ControlAllHumanoid TrialNothing3
#define DrawEffect TrialNothing4
#define DoItemProc TrialNothing5
#define DoMiscProc TrialNothing6
#define draw_visible_characters_ TrialNothing7
#define DrawTrialTerrainChunks TrialNothing8 /* and the map, main.c */
#define DrawTrialTerrainOrnaments TrialNothing9
#define StartDrawing TrialStep
#define EndDrawing TrialEndStep
#define GetRealPad TrialLeaving
#else
#define EndDrawing TrialEndScreen
#endif
#ifdef TRIAL_PREVIEW /* PreviewTrialTerrain.c */
#define DrawTrialTerrainChunks TrialNothing8
#define DrawTrialTerrainOrnaments TrialNothing9
#define UpdateTrialTerrainChunks TrialPreviewChunks
#endif
#ifdef TRIAL_SETUP /* SetupTrialMission.c */
#define UpdateTrialTerrainChunks TrialMissionChunks
#endif
#ifdef TRIAL_THEME /* LoadTrialEditorTheme.c frees the file of each model */
#define LoadOrnament TrialLoadOrnament
#undef valloc
#define valloc TrialAlloc
#endif
#if defined(TRIAL_EDITOR) || defined(TRIAL_PREVIEW)
#define GetRealPad TrialEditorPad
#endif
#ifdef TRIAL_PATROLS /* Start does both things, one with a patrol being made and the other without it */
#define GetRealPad TrialEditorPad
#include <psxsdk/libetc.h>
#undef PADstart
#define PADstart PADselect
#endif
#ifdef TRIAL_TEXT
#define GetRealPad TrialTextPad
#endif
#ifdef TRIAL_CARD
#define GsSortSprite TrialSortCard
#endif
#ifdef TRIAL_CONFIRM
#define ReadTrialMenuPad TrialConfirmPad
#define LoadTrialConfirmationGraphics TrialLoadConfirmation
#define SetupTrialMission TrialLoadMission
#endif
#ifdef TRIAL_COMMANDS
#define GetRealPad TrialCommandsPad
#endif
