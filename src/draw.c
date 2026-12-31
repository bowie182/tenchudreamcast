/* What the drawing code of the game (EFFECT.C, ITEM.C and INFOVIEW.C) needs from the PS1 libraries
 * and from 3DCTRL.C and IMAGES.C. Instead of drawing it takes note, 30 times per second, of what
 * WalkPackets() and WalkObject() then give to main.c. */
#include "main.exe.h"
#include "action.h"
#include "afterimage.h"
#include "effect.h"
#include "font.h"
#include "images.h"
#include "infoview.h"
#include "item.h"
#include "misc.h"
#include "model.h"
#include "padcmd.h"
#include "tim.h"
#include "tmdfast.h"
#include "tuning.h"
#include "vmemory.h"
#include "filesystem.h"

#include "walk.h"

extern float sqrtf(float);
extern int sprintf(char *out, const char *format, ...), printf(const char *format, ...);

#define COUNT(array) (sizeof(array) / sizeof((array)[0]))
#define VIEW_DISTANCE 320 /* SCREEN of main.c */
#define MAX_COORDINATE 1023 /* of the GTE */

/* The game adds its priority to `org`. The least is the nearest */
static GsOT_TAG depths[1];
static GsOT table = {0, depths};
GsOT *OTablePt = &table;

/* The matrices of the GTE, for the game */
static MATRIX current;
MATRIX GsWSMATRIX; /* the turn of the camera; what is drawn is relative to where it is */

void SetRotMatrix(MATRIX *matrix) { memcpy(current.m, matrix->m, sizeof(current.m)); }
void SetTransMatrix(MATRIX *matrix) { memcpy(current.t, matrix->t, sizeof(current.t)); }

void GsSetLsMatrix(MATRIX *matrix) { current = *matrix; }

VECTOR *ApplyRotMatrix(SVECTOR *in, VECTOR *out)
{
    long *to = &out->vx;
    int i;

    for (i = 0; i < 3; i++)
        to[i] = (current.m[i][0] * in->vx + current.m[i][1] * in->vy + current.m[i][2] * in->vz) >> FIXED_SHIFT;
    return out;
}

void RotTrans(SVECTOR *in, VECTOR *out, long *flag)
{
    ApplyRotMatrix(in, out);
    out->vx += current.t[0];
    out->vy += current.t[1];
    out->vz += current.t[2];
    if (flag != 0)
        *flag = 0;
}

/* Without the translation */
VECTOR *ApplyMatrixLV(MATRIX *matrix, VECTOR *in, VECTOR *out)
{
    VECTOR from = *in;
    int i;

    for (i = 0; i < 3; i++)
        (&out->vx)[i] = (matrix->m[i][0] * from.vx + matrix->m[i][1] * from.vy + matrix->m[i][2] * from.vz) >> FIXED_SHIFT;
    return out;
}

SVECTOR *ApplyMatrixSV(MATRIX *matrix, SVECTOR *in, SVECTOR *out)
{
    VECTOR at;

    at.vx = in->vx;
    at.vy = in->vy;
    at.vz = in->vz;
    ApplyMatrixLV(matrix, &at, &at);
    out->vx = at.vx;
    out->vy = at.vy;
    out->vz = at.vz;
    return out;
}

static short Clamp(long at)
{
    return at < -MAX_COORDINATE ? -MAX_COORDINATE : at > MAX_COORDINATE ? MAX_COORDINATE : at;
}

/* From the centre of the screen; 0 behind the camera */
long RotTransPers(SVECTOR *in, long *xy, long *fog, long *flag)
{
    VECTOR at;

    RotTrans(in, &at, flag);
    if (at.vz < 0)
        at.vz = 0;
    if (xy != 0)
    {
        float scale = (float)VIEW_DISTANCE / (at.vz > 0 ? at.vz : 1);

        ((short *)xy)[0] = Clamp(at.vx * scale);
        ((short *)xy)[1] = Clamp(at.vy * scale);
    }
    return (at.vz > 0xFFFF ? 0xFFFF : at.vz) / 4;
}

static void Multiply(MATRIX *by, MATRIX *matrix)
{
    MATRIX in = *matrix;
    int i, j;

    for (i = 0; i < 3; i++)
    {
        long sum = by->t[i];

        for (j = 0; j < 3; j++)
        {
            matrix->m[i][j] = (by->m[i][0] * in.m[0][j] + by->m[i][1] * in.m[1][j] + by->m[i][2] * in.m[2][j]) >>
                              FIXED_SHIFT;
            sum += by->m[i][j] * in.t[j] >> FIXED_SHIFT; /* less than 2^19 */
        }
        matrix->t[i] = sum;
    }
}

/* From the coordinates of a model to those of the world */
void GsGetLw(GsCOORDINATE2 *from, MATRIX *out)
{
    *out = from->coord;
    for (from = from->super; from != 0; from = from->super)
        Multiply(&from->coord, out);
}

/* and to those of the camera */
void GsGetLs(GsCOORDINATE2 *from, MATRIX *out)
{
    GsGetLw(from, out);
    out->t[0] -= ViewInfo.vpx;
    out->t[1] -= ViewInfo.vpy;
    out->t[2] -= ViewInfo.vpz;
    Multiply(&GsWSMATRIX, out);
}

/* Turns the world to how it is seen from the camera, with y down and z forward */
int GsSetRefView2(GsRVIEW2 *view)
{
    float x = view->vrx - view->vpx, y = view->vry - view->vpy, z = view->vrz - view->vpz;
    float flat = sqrtf(x * x + z * z), length, side, front, down, ahead;
    short(*m)[3] = GsWSMATRIX.m;

    if (flat < 1) /* straight down: any direction is good */
        x = 0, z = flat = 1;
    length = sqrtf(flat * flat + y * y);
    side = x / flat * FIXED_ONE;
    front = z / flat * FIXED_ONE;
    down = y / length;
    ahead = flat / length;
    m[0][0] = front;
    m[0][1] = 0;
    m[0][2] = -side;
    m[1][0] = -side * down;
    m[1][1] = ahead * FIXED_ONE;
    m[1][2] = -front * down;
    m[2][0] = side * ahead;
    m[2][1] = down * FIXED_ONE;
    m[2][2] = front * ahead;
    return 0;
}

void GsSetProjection(long distance) {}

void GsInitCoordinate2(GsCOORDINATE2 *parent, GsCOORDINATE2 *out)
{
    memset(out, 0, sizeof(*out));
    out->coord.m[0][0] = out->coord.m[1][1] = out->coord.m[2][2] = FIXED_ONE;
    out->super = parent;
}

VECTOR *GetAbsolutePosition(ModelType *model, short x, short y, short z)
{
    static VECTOR at;
    SVECTOR offset = {0};
    MATRIX matrix;

    offset.vx = x;
    offset.vy = y;
    offset.vz = z;
    GsGetLw(&model->locate, &matrix);
    GsSetLsMatrix(&matrix);
    RotTrans(&offset, &at, 0);
    return &at;
}

/* What there is to draw */
static WalkPacket packets[WALK_MAX_PACKETS];
static struct
{
    const WalkModel *model;
    MATRIX matrix;
    int hidden;
} objects[WALK_MAX_OBJECTS];
static int packet_count, object_count, pause_at;

void DrawStart(void)
{
    packet_count = object_count = 0;
    pause_at = -1;
}

const WalkPacket *WalkPackets(int *count)
{
    *count = packet_count < COUNT(packets) ? packet_count : COUNT(packets);
    return packets;
}

const WalkModel *WalkObject(int number, const void **matrix, unsigned *hidden)
{
    if (number >= object_count)
        return 0;
    *hidden = objects[number].hidden;
    *matrix = &objects[number].matrix;
    return objects[number].model;
}

/* When there are too many the last ones, which are of the HUD, take the place of the first */
static u32 *Packet(int priority, int length)
{
    WalkPacket *packet = &packets[packet_count++ % COUNT(packets)];

    packet->depth = priority * 4;
    packet->length = length;
    packet->blend = -1;
    return (u32 *)packet->words;
}

static u32 Corner(int x, int y) { return (y + 120) << 16 | (x + (WalkWide ? WalkWide : SCREEN_W) / 2 & 0xFFFF); }

/* As in IMAGES.C; these images have 16 colours. The last ones are only for GsSortSprite() */
static GsIMAGE Images[N_IMAGES + N_KEHAI_IMAGES];

/* The game asks for the bars of life and the sign of alert to be mixed with the picture behind, but the PS1 only does it with
 * some of their texels and PsyZ with all of them: they were seen through, differently with each background, so also with each
 * camera. See solid_bars() in tools/languages.py */
void GsSortSprite(GsSPRITE *sprite, GsOT *ot, unsigned short priority)
{
    int angle = sprite->rotate / 360, sine = rsin(angle), cosine = rcos(angle), i; /* degrees * 4096 */
    int edge = sprite->rotate != 0; /* turned, a line of what is after it in the VRAM was seen along its sides */
    int bar = (u8 *)sprite >= (u8 *)LifeBarStyle && (u8 *)sprite < (u8 *)(LifeBarStyle + N_LIFE_BAR_STYLES);
    u32 *out;

    if (sprite->attribute & GS_ATTR_HIDDEN)
        return;
    if (sprite >= KehaiImage && sprite < KehaiImage + N_KEHAI_IMAGES) /* before, so it is drawn over the rest of the sign */
    {
        GsSPRITE solid = *sprite;

        solid.attribute &= ~GS_ATTR_SEMITRANS_ENABLE;
        solid.cx = Images[N_IMAGES + (sprite - KehaiImage)].cx;
        solid.cy = Images[N_IMAGES + (sprite - KehaiImage)].cy;
        GsSortSprite(&solid, ot, priority);
    }
    out = Packet(priority, 9);
    *out++ = (sprite->attribute & GS_ATTR_SEMITRANS_ENABLE && !bar ? 0x2E : 0x2C) << 24 | sprite->b << 16 | sprite->g << 8 |
             sprite->r;
    for (i = 0; i < 4; i++)
    {
        int x = ((i & 1 ? sprite->w : 0) - sprite->mx) * sprite->scalex >> FIXED_SHIFT;
        int y = ((i & 2 ? sprite->h : 0) - sprite->my) * sprite->scaley >> FIXED_SHIFT;
        int mirrored = sprite->attribute >> 23 & 1; /* CHARACTER_SELECTION_MIRROR_X */
        int turned = sprite->attribute >> 22 & 1; /* and upside down, half of the swords of the options */
        int u = sprite->u + ((i & 1) != mirrored ? sprite->w - edge : 0), v = sprite->v + ((i >> 1) != turned ? sprite->h - edge : 0);

        *out++ = Corner(sprite->x + (x * cosine - y * sine >> FIXED_SHIFT),
                        sprite->y + (x * sine + y * cosine >> FIXED_SHIFT));
        *out++ = (u > 255 ? 255 : u) | (v > 255 ? 255 : v) << 8 |
                 (i == 0   ? sprite->cy << 6 | sprite->cx >> 4
                  : i == 1 ? sprite->tpage | (sprite->attribute >> GS_ATTR_BLEND_MODE_SHIFT & 3) << 5
                           : 0) << 16;
    }
}

void GsSortLine(GsLINE *line, GsOT *ot, unsigned short priority)
{
    u32 *out = Packet(priority, 3);

    out[0] = 0x40000000 | line->b << 16 | line->g << 8 | line->r;
    out[1] = Corner(line->x0, line->y0);
    out[2] = Corner(line->x1, line->y1);
}

/* POLY_F4, POLY_FT4 and POLY_GT4, the ones that are used */
void GsSortPoly(void *primitive, GsOT *ot, unsigned short priority)
{
    const u32 *in = (const u32 *)primitive + 1;
    int code = *in >> 24 & ~2, step = code == 0x3C ? 3 : code == 0x2C ? 2 : 1, length = 1 + 4 * step - (step == 3), i;
    u32 *out = Packet(priority, length);

    memcpy(out, in, length * 4);
    for (i = 1; i < length; i += step)
        out[i] = Corner((short)in[i], (short)(in[i] >> 16));
}

void SetPolyF4(POLY_F4 *poly) { setPolyF4(poly); }
void SetPolyFT4(POLY_FT4 *poly) { setPolyFT4(poly); }
void SetSemiTrans(void *primitive, int on) { setSemiTrans((POLY_F4 *)primitive, on); }

/* The colour that covers the screen: a POLY_F4 and then its blending */
void AddPrim(void *ot, void *primitive)
{
    u32 command = ((u32 *)primitive)[1];

    if ((command >> 24 & ~2) == 0x28 || (command >> 24 & ~2) == 0x3C)
        GsSortPoly(primitive, OTablePt, (GsOT_TAG *)ot - depths);
    else if (command >> 24 == 0xE1 && packet_count > 0)
        packets[(packet_count - 1) % COUNT(packets)].blend = command >> 5 & 3;
}

/* On the picture that is already on the screen, from its corner: the word of the pause and the layers of
 * the fade to black, each over the last ones. Here the picture is drawn again with them */
void DrawPrim(void *primitive)
{
    WalkPacket *packet;
    int i, step;

    if (((u32 *)primitive)[1] >> 24 == 0x3E || ((u32 *)primitive)[1] >> 24 == 0x3C)
    {
        if (pause_at < 0)
        {
            MenuLegend();
            pause_at = packet_count;
        }
        packet_count = pause_at; /* instead of the last one */
    }
    i = packet_count;
    AddPrim(depths, primitive);
    if (packet_count == i)
        return; /* the blending of the last one */
    packet = &packets[i % COUNT(packets)];
    step = packet->length == 12 ? 3 : 1;
    for (i = 1; i < packet->length; i += step)
        packet->words[i] = Corner((short)packet->words[i] - 320, (short)(packet->words[i] >> 16) - 240);
}
DRAWENV *GetDrawEnv(DRAWENV *env) { return env; }
DRAWENV *PutDrawEnv(DRAWENV *env) { return env; }
DISPENV *GetDispEnv(DISPENV *env)
{
    setRECT(&env->disp, 0, 0, SCREEN_W, SCREEN_H);
    return env;
}
/* The game does it to put a screen there, but for the keyboard of the editor, over the textures of others */
int ClearImage(RECT *rect, u8 r, u8 g, u8 b)
{
    if (rect->x >= 640)
    {
        static u16 nothing[256 * 16];
        RECT piece = *rect;

        for (piece.h = 1; piece.w <= 256 && piece.y < rect->y + rect->h; piece.y += piece.h)
        {
            piece.h = rect->y + rect->h - piece.y < 16 ? rect->y + rect->h - piece.y : 16;
            LoadImage(&piece, (u_long *)nothing);
        }
        return 0;
    }
    WalkMenu = 1;
    DrawStart();
    if (WalkTrial && rect->h >= 480)
        VSync(4); /* the second one shows the first: the images that come now go over those of the last screen */
    return 0;
}

/* The water: moved at once, and AddPrim() finds nothing to draw */
void SetDrawMove(DR_MOVE *primitive, RECT *from, int x, int y)
{
    ((u32 *)primitive)[1] = 0;
    MoveImage(from, x, y);
}

PACKET *GsGetWorkBase(void)
{
    static u32 work[64]; /* they are copied at once */

    return (PACKET *)work;
}
void GsSetWorkBase(PACKET *work) {}

/* The subtitles, in the upper half of the page where the game keeps them, as the pictures of briefing_screen_.c reach the lower one. Its own SetupTelop.c
 * takes the letters from the ROM of the PS1 */
#define TELOP_WIDE (WalkLanguage == WALK_JAPANESE) /* two bytes for each letter, and larger */
#define TELOP_ACROSS 240 /* texels in a row: what is after them in the page is of others */
#define TELOP_SIZE(texels) ((texels) * (TELOP_WIDE ? 4 : 3) / 6) /* the others one to one, as each pixel is two of the screen */
int (*DrawGlyph)(unsigned code, unsigned short *pixels);
static struct { short u, row, wide; } letter[64];
static int letters;

void SetupTelop(u8 *text, short line)
{
    static unsigned short pixels[WALK_GLYPH * WALK_GLYPH];
    int u = 0, row = 0;
    RECT to = {.h = WALK_GLYPH};

    for (letters = 0; letters < COUNT(letter) && *text != 0; letters++, text++)
    {
        unsigned code = *text;
        int wide, i;

        if (TELOP_WIDE)
        {
            if (code < 0x80 || text[1] == 0)
                break;
            code = code << 8 | *++text;
        }
        wide = DrawGlyph(code, pixels);
        if (u + wide > TELOP_ACROSS)
            row++, u = 0;
        if (row == 2)
            break;
        to.x = TELOP_VRAM_X + u;
        to.y = 256 - (2 - row) * WALK_GLYPH;
        to.w = wide;
        for (i = 0; i < wide * WALK_GLYPH; i++)
            pixels[i] = pixels[i / wide * WALK_GLYPH + i % wide];
        LoadImage(&to, (u_long *)pixels);
        DrawSync(0);
        letter[letters].u = u;
        letter[letters].row = row;
        letter[letters].wide = wide;
        u += wide;
    }
}

s32 telop_text_width_(u8 *text)
{
    int i, wide = 0;

    for (i = 0; i < letters; i++)
        wide += letter[i].wide;
    return TELOP_SIZE(wide);
}

void draw_telop_line_(GsOT_TAG *org, s32 x, s32 y, u8 *text)
{
    int i, corner, along = 0;

    y += (TELOP_BITMAP_SIZE - TELOP_SIZE(WALK_GLYPH)) / 2;
    for (i = 0; i < letters && *text != 0; i++)
    {
        u32 *out = Packet(org - depths, 9);

        *out++ = 0x2C808080;
        for (corner = 0; corner < 4; corner++)
        {
            int right = (corner & 1) * letter[i].wide, low = corner >> 1;
            int v = 256 - (2 - letter[i].row - low) * WALK_GLYPH, u = letter[i].u + right;

            *out++ = Corner(x + TELOP_SIZE(along + right), y + low * TELOP_SIZE(WALK_GLYPH));
            *out++ = u | (v > 255 ? 255 : v) << 8 |
                     (corner == 1 ? 2 << 7 | TELOP_VRAM_X / 64 : 0) << 16; /* 16 bits, upper half */
        }
        along += letter[i].wide;
    }
}

/* A model with the matrix that the game has just set */
void DrawPiece(const void *model, int hidden)
{
    if (object_count == COUNT(objects))
        return;
    objects[object_count].model = model;
    objects[object_count].hidden = hidden;
    objects[object_count++].matrix = current;
}
void DrawTMD(GsDOBJ2 *object, GsOT *ot, s32 mode) { DrawPiece(object->tmd, 0); }

/* The squares of the editor, with that matrix too */
void DrawQuads(const SVECTOR *vertex, const TMD_P_TNG4 *quad, int count)
{
    for (; count > 0; count--, quad++)
    {
        const u8 *in = (const u8 *)quad;
        const u16 *index = &quad->v0;
        int x[4], y[4], i, far = 0;
        u32 *out;

        for (i = 0; i < 4; i++)
        {
            const SVECTOR *v = &vertex[index[i]];
            int at[3], k;

            for (k = 0; k < 3; k++)
                at[k] = (current.m[k][0] * v->vx + current.m[k][1] * v->vy + current.m[k][2] * v->vz >> FIXED_SHIFT) + current.t[k];
            if (at[2] < VIEW_DISTANCE / 2)
                break;
            x[i] = at[0] * VIEW_DISTANCE / at[2];
            y[i] = at[1] * VIEW_DISTANCE / at[2];
            far += at[2];
        }
        if (i < 4 || (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]) <= 0)
            continue;
        out = Packet(0, 12);
        packets[(packet_count - 1) % COUNT(packets)].depth = far / 16;
        for (i = 0; i < 4; i++)
        {
            *out++ = (i == 0 ? 0x3Cu << 24 : 0) | *(const u32 *)(in + 20 + 4 * i) & 0xFFFFFF;
            *out++ = Corner(x[i], y[i]);
            *out++ = *(const u32 *)(in + 4 + 4 * i);
        }
    }
}

/* The shadows. Bringing them closer and making them smaller at the same time leaves them where they
 * were on the screen, and over the floor */
void GsSortObject4(GsDOBJ2 *object, GsOT *ot, int shift, unsigned long *scratch)
{
    int i;

    for (i = 0; i < 9; i++)
        current.m[i / 3][i % 3] -= current.m[i / 3][i % 3] / 16;
    for (i = 0; i < 3; i++)
        current.t[i] -= current.t[i] / 16;
    /* The PS1 takes some light away and the Dreamcast only a part of what there is, too little here */
    for (i = 0; i < 4; i++)
        DrawTMD(object, ot, 0);
}

/* The next ones, as in 3DCTRL.C */
short DrawModel(ModelType *model)
{
    MATRIX matrix;

    if (model->attribute & MODEL_ATTR_HIDDEN)
        return 0;
    GsGetLs(&model->locate, &matrix);
    GsSetLsMatrix(&matrix);
    if (RotTransPers(&UnitVector, 0, 0, 0) >> 2 > DEPTH_LIMIT)
        return 0;
    DrawTMD(&model->object, OTablePt, 0);
    return 1;
}

short DrawSprite(Sprite3D *sprite)
{
    MATRIX matrix;
    long depth;

    if (((ModelType *)sprite)->attribute & MODEL_ATTR_HIDDEN)
        return 0;
    GsGetLs(&((ModelType *)sprite)->locate, &matrix);
    GsSetLsMatrix(&matrix);
    depth = (RotTransPers(&UnitVector, (long *)&sprite->sprite.x, 0, 0) >> 2) - 5;
    if (depth < 1 || depth > DEPTH_LIMIT)
        return 0;
    sprite->sprite.scalex = sprite->sprite.scaley = (sprite->scale >> 2) * PROJECTION_DISTANCE / depth;
    GsSortSprite(&sprite->sprite, OTablePt, depth);
    return 1;
}

/* The data of a model is a WalkModel */
ModelType *LoadModel(u_long *data)
{
    ModelType *model = vcalloc(sizeof(*model), 0);

    INITIALIZE_MODEL_INSTANCE(model, &World.locate);
    model->object.tmd = data;
    return model;
}

Sprite3D *SetupSprite(Sprite3D *from, GsIMAGE *image)
{
    Sprite3D *sprite = vcalloc(sizeof(*sprite), 0);

    if (from != 0)
    {
        *sprite = *from;
        return sprite;
    }
    INITIALIZE_MODEL_STATE((ModelType *)sprite, &World.locate);
    sprite->scale = FIXED_ONE;
    InitSprite(image, &sprite->sprite);
    return sprite;
}

static int TexturePage(GsIMAGE *image, int blend)
{
    return (image->pmode & 3) << 7 | blend << 5 | (image->py & 256) >> 4 | (image->px & 1023) >> 6;
}

GsIMAGE *GetImage(ImageArchiveId id) { return &Images[id]; }

void SetupImageToPolyFT4(GsIMAGE *image, POLY_FT4 *poly, short x, short y)
{
    int u = image->px << 2 - (image->pmode & 3) & 255, v = image->py & 255, w = image->pw << 2 - (image->pmode & 3), h = image->ph;

    setPolyFT4(poly);
    setRGB0(poly, 127, 127, 127);
    poly->tpage = TexturePage(image, 1);
    poly->clut = image->cy << 6 | image->cx >> 4;
    setXYWH(poly, x, y, w, h);
    setUV4(poly, u, v, u + w, v, u, v + h, u + w, v + h);
}


void InitSprite(GsIMAGE *image, GsSPRITE *sprite)
{
    memset(sprite, 0, sizeof(*sprite));
    sprite->r = sprite->g = sprite->b = 0x80;
    sprite->scalex = sprite->scaley = FIXED_ONE;
    sprite->w = image->pw << (2 - (image->pmode & 3));
    sprite->h = image->ph;
    sprite->mx = sprite->w / 2;
    sprite->my = sprite->h / 2;
    sprite->u = (image->px & 63) << (2 - (image->pmode & 3));
    sprite->v = image->py;
    sprite->tpage = TexturePage(image, 0);
    sprite->cx = image->cx;
    sprite->cy = image->cy;
}

void SetupImageToPolyGT4(GsIMAGE *image, POLY_GT4 *poly, int x, int y)
{
    int width = image->pw * 4, height = image->ph;

    setlen(poly, 12);
    setcode(poly, 0x3C);
    setXY4(poly, x, y, x + width, y, x, y + height, x + width, y + height);
    poly->u0 = poly->u2 = image->px * 4;
    poly->u1 = poly->u3 = poly->u0 + width;
    poly->v0 = poly->v1 = image->py;
    poly->v2 = poly->v3 = poly->v0 + height;
    poly->clut = image->cy << 6 | image->cx >> 4;
    poly->tpage = TexturePage(image, 1);
}

/* The images of the screens. shortcut: not checked, unlike those of the stage, as extract.py takes them
 * from a disc that it knows; check them if they ever come from elsewhere */
short GetTIMInfo(u_long *data, GsIMAGE *image)
{
    const TIMFile *file = (const TIMFile *)data;
    const TIMDataBlock *block = file->image.blocks;

    memset(image, 0, sizeof(*image));
    image->pmode = file->image.mode;
    if (TIM_HAS_CLUT(file->image.mode))
    {
        image->cx = block->position.x;
        image->cy = block->position.y;
        image->cw = block->size.width;
        image->ch = block->size.height;
        image->clut = (u_long *)block->data;
        block = (const TIMDataBlock *)((const u8 *)block + block->byte_size);
    }
    image->px = block->position.x;
    image->py = block->position.y;
    image->pw = block->size.width;
    image->ph = block->size.height;
    image->pixel = (u_long *)block->data;
    return 1;
}

short LoadTIM(u_long *data)
{
    GsIMAGE image;
    RECT to;

    GetTIMInfo(data, &image);
    if (image.clut != 0)
    {
        setRECT(&to, image.cx, image.cy, image.cw, image.ch);
        LoadImage(&to, image.clut);
    }
    setRECT(&to, image.px, image.py, image.pw, image.ph);
    LoadImage(&to, image.pixel);
    DrawSync(0);
    return 1;
}

void LoadTIMAndFree(u_long *data)
{
    LoadTIM(data);
    vfree(data);
}

void LoadTIMpackAndFree(u_long *data)
{
    int i;

    for (i = 0; i < (u16)data[1]; i++)
        LoadTIM((u_long *)((u8 *)data + 8 + data[2 + i]));
    vfree(data);
}

u_long *get_tim_from_archive(ArcFile *archive, int index)
{
    return (u_long *)((u8 *)archive + ARC_ENTRY_TABLE_OFFSET + archive->entry[index].offset);
}

/* A picture that fills the screen. Its index, for which there is no use, has no cells */
typedef struct
{
    BackGround ground;
    GsIMAGE image;
} Picture;

BackGround *SetupBG(GsIMAGE *image, short w, short h)
{
    Picture *picture = vcalloc(sizeof(*picture), 0);

    picture->image = *image;
    return &picture->ground;
}

short DrawBG(BackGround *ground)
{
    GsIMAGE strip = ((Picture *)ground)->image;
    GsSPRITE sprite;
    int left = strip.pw, x = -SCREEN_W / 2;

    /* by texture pages, as it is wider than what one primitive reaches */
    for (; left > 0; left -= 64, strip.px += 64, x += sprite.w)
    {
        strip.pw = left < 64 ? left : 64;
        InitSprite(&strip, &sprite);
        sprite.mx = sprite.my = 0;
        sprite.x = x;
        sprite.y = -SCREEN_H / 2;
        GsSortSprite(&sprite, OTablePt, ground->sz);
    }
    return 0;
}

void DisposeBG(BackGround *ground) { vfree(ground); }

BackGround *load_background_(u_long *data)
{
    GsIMAGE image;
    BackGround *ground;

    GetTIMInfo(data, &image);
    LoadTIM(data);
    ground = SetupBG(&image, SCREEN_W, SCREEN_H);
    ground->sz = 100;
    return ground;
}

/* One block of a TIM: where it is in the VRAM. Returns its size, or 0 */
static u32 ReadBlock(const MotionFile *file, u32 at, short *rect)
{
    const u32 *block = (const u32 *)((u8 *)file->data + at);

    if (at > file->size || file->size - at < 12 || block[0] < 12 || block[0] > file->size - at)
        return 0;
    memcpy(rect, block + 1, 4 * sizeof(*rect));
    return block[0];
}

/* The texture pack is that of TpdUpload() */
int DrawImages(const MotionFile *file)
{
    const u32 *head = file->data;
    int i;

    if (file->size < 8 + sizeof(*head) * COUNT(Images) || (u16)head[1] < COUNT(Images))
        return -1;
    for (i = 0; i < COUNT(Images); i++)
    {
        GsIMAGE *image = &Images[i];
        u32 at = head[2 + i] + 8, size;

        if ((at & 3) || at > file->size || file->size - at < 8 || *(u32 *)((u8 *)file->data + at + 4) != 8)
            return -1; /* not one of 16 colours */
        size = ReadBlock(file, at + 8, &image->cx);
        if (size == 0 || (size & 3) || ReadBlock(file, at + 8 + size, &image->px) == 0)
            return -1;
    }
    return 0;
}

/* The map, a single image of 16 colours in a texture pack, already in the VRAM */
int DrawChart(const MotionFile *file)
{
    const u32 *head = file->data;
    GsIMAGE image = {0};
    u32 at, size;

    if (file->size < 12 || (u16)head[1] < 1)
        return -1;
    at = head[2] + 8;
    if ((at & 3) || at > file->size || file->size - at < 8 || *(u32 *)((u8 *)file->data + at + 4) != 8)
        return -1;
    size = ReadBlock(file, at + 8, &image.cx);
    if (size == 0 || (size & 3) || ReadBlock(file, at + 8 + size, &image.px) == 0)
        return -1;
    InitSprite(&image, &MapImage);
    return 0;
}

/* A texture that moves, already in the VRAM: the one of that number in a texture pack */
/* One of the last pictures of 16 colours of a pack, counting from its end, as -1 */
int DrawVerse(const MotionFile *file, int number, GsIMAGE *image)
{
    const u32 *head = file->data;
    u32 at, count;

    if (file->size < 8 || (count = (u16)head[1]) < (u32)-number || (file->size - 8) / 4 < count)
        return -1;
    at = head[2 + count + number] + 8;
    if ((at & 3) || at > file->size || file->size - at < 8 || (image->pmode = *(u32 *)((u8 *)file->data + at + 4)) != 8 ||
        (count = ReadBlock(file, at + 8, &image->cx)) == 0 || (count & 3) || ReadBlock(file, at + 8 + count, &image->px) == 0)
        return -1;
    return 0;
}

int DrawScroll(const MotionFile *file, int number, int x, int y)
{
    const u32 *head = file->data;
    GsIMAGE image = {0};
    u32 at;

    if (file->size < 8 || number >= (u16)head[1] || (file->size - 8) / 4 <= number)
        return -1;
    at = head[2 + number] + 8;
    if ((at & 3) || at > file->size || file->size - at < 8 || *(u32 *)((u8 *)file->data + at + 4) != 2 ||
        ReadBlock(file, at + 8, &image.px) == 0)
        return -1; /* not one of 16 bits */
    SetupTexScroll(&image, x, y);
    return 0;
}

u_long *GetArcData(int index)
{
    char name[24];

    sprintf(name, "item/%d.mad", index);
    return FileRead((u8 *)name);
}

/* And from the parts of these files that are not reached: the reading of the textures that move, see
 * DrawScroll() and DrawChart(), the pause and the debug menus */
char msg_item_dispose_fail[] = "item dispose fail   id %d  mode %d", fmt_not_support_yet[] = "not support yet %d";
char fmt_item_storing_size_too[1], str_select_item[1], str_number_of[1], str_item_layout_option[1], msg_clear_ok[1];
char str_select_option[1], str_opt[1], path_chizu_tim[1];
RECT ScreenRect;
u8 ComBuf[PAD_PORT_COUNT][PAD_REPORT_BUFFER_SIZE], align[6]; /* see WalkStep() */
s16 CheatSeq[33], ForbiddenCommand[33]; /* no code is all 0: there are none here. The pause compares up to as many */
s32 MapSlideX, MapSlideY;
u8 DemoBackupArea[64], *ImagePath;
TAdtSelect DEBUG_MENU_ITEM_CHOICE_OPTIONS[ITEM_N], DEBUG_MENU_MAIN_SCREEN_OPTIONS[11], sel_quantity[4];
TAdtSelect DEBUG_MENU_ITEM_LAYOUT_OPTIONS[5], sel_okcancel2[3], DEBUG_MENU_HIDDEN_EFFECT_SPAWN_OPTIONS[31];

void AdtMessageBox(char *format, ...) { printf("%s\n", format); }
s32 AdtSelect(char *title, TAdtSelect *menu, s32 mode) { return -1; }
u_long *PathFileRead(u8 *folder, u8 *name)
{
    char path[80];

    if (strlen((char *)folder) + strlen((char *)name) >= sizeof(path))
        SystemOut(name);
    return FileRead((u8 *)strcat(strcpy(path, (char *)folder), (char *)name));
}
int PadInfoMode(int port, int term, int offset) { return 0; }
void LayoutEnemyOption(void) {}
void FileOption(void) {}
void PlayerOption(void) {}
void debug_menu_stage_option(void) {}
