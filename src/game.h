/* Included before every file of the game. */

/* draw.c has these: those of PsyZ share their matrix with the drawing, or draw, or their
 * primitives have a longer tag */
#define SetPolyF4 GameSetPolyF4
#define SetSemiTrans GameSetSemiTrans
#define SetRotMatrix GameSetRotMatrix
#define SetTransMatrix GameSetTransMatrix
#define ApplyRotMatrix GameApplyRotMatrix
#define RotTrans GameRotTrans
#define RotTransPers GameRotTransPers
#define AddPrim GameAddPrim
#define SetDrawMove GameSetDrawMove
#define FntPrint GameFntPrint
#define SetPolyFT4 GameSetPolyFT4
#define DrawPrim GameDrawPrim
#define GetDrawEnv GameGetDrawEnv
#define PutDrawEnv GamePutDrawEnv
#define GetDispEnv GameGetDispEnv
#define ClearImage GameClearImage
#define VSync GameVSync /* walk.c */
#define PadGetState GamePadGetState /* menu.c */

#include "common.h"
#include "ram_layout.h"

/* The fast memory of the PS1 is ordinary memory here */
extern char scratchpad[];
#undef TENCHU_SCRATCHPAD_ADDRESS
#define TENCHU_SCRATCHPAD_ADDRESS ((int)scratchpad)
/* And so is what its programs leave to one another */
extern char tenchu_state[];
#undef TENCHU_PERSISTENT_STATE_ADDRESS
#define TENCHU_PERSISTENT_STATE_ADDRESS ((int)tenchu_state)
