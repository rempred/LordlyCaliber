/*
 * Interpolate prologue image colors and draw scaled or masked images.
 * Set up sprite fades and supply the border rows and the D_801B3DE0
 * caption table used by the card script.
 */
#include "common/bcopy.h"
#include "common/types.h"
#include "game/boot_display_frame_buffers.h"
#include "game/combat_draw_commands.h"
#include "game/ovl06_scene_calls.h"
#include "game/ovl06_texture.h"
#include "game/ovl06_tween.h"
#include "game/title_image_header.h"

typedef struct TweenFA5 {
    u16 state;
    u8 unk02[0x16];
    s16 t;
    s16 n;
    s16 cur[4];
    s16 from[4];
    s16 to[4];
    u8 unk34[4];
    void *bufA;
    void *bufB;
} TweenFA5;

/* The draw path also consumes the transform and the fields after the tween. */
typedef struct {
    u8 unk00[4];
    void *image;
    float x, y;
    float field_10, field_14;
    u8 unk18[0x1C];
    s32 buffer_index;
    void *buffers[2];
    s32 radius, center_x, center_y;
} TweenDraw;

typedef struct {
    u16 state;
    u8 unk02[2];
    float x, y;
    void *image;
    s16 alpha, elapsed, duration, start, end;
} SpriteFade;

typedef struct { s16 left, right; } Span;

typedef float f32;

extern const s32 D_801B48A4[];
extern CombatDrawCommand *gTitleCardDisplayListCursor;
extern u16 gCardMatrixCount;

void *resource_free(void *p);
void *resource_alloc(u32 bytes);
void guScaleF(f32 mf[4][4], f32 x, f32 y, f32 z);
void guMtxF2L(f32 mf[4][4], void *m);

void func_000fd610(u8 *record, s16 duration, u16 *from, u16 *to)
{
    TweenFA5 *tw = (TweenFA5 *)record;
    s32 i;

    for (i = 0; i < 4; i++) {
        tw->from[i] = from[i];
        tw->to[i] = to[i];
    }
    tw->t = 0;
    tw->n = duration;
}

void func_000fd64c(TweenFA5 *tw) {
    s32 i;
    switch (tw->state) {
        case 0xFFFF:
            tw->state = 0xFFFE;
            return;
        case 0xFFFE:
            tw->state = 0xFFFD;
            return;
        case 0xFFFD:
            resource_free(tw->bufA);
            resource_free(tw->bufB);
            tw->state = 0;
            return;
        case 0:
            return;
        default:
            if (tw->t < tw->n) {
                for (i = 0; i < 4; i++) {
                    tw->cur[i] = tw->from[i] + (tw->to[i] - tw->from[i]) * tw->t / tw->n;
                }
                tw->t++;
            } else {
                for (i = 0; i < 4; i++) {
                    tw->cur[i] = tw->to[i];
                }
            }
            break;
    }
}

#define MARK_ROWS(horizontal, vertical) { \
    Span *bottom, *top; \
    coordinate = center_y + (vertical); \
    if (coordinate >= source->height) coordinate = source->height - 1; \
    bottom = (Span *)((u32)coordinate * sizeof(Span) + (u32)spans); \
    coordinate = center_y - (vertical); \
    if (coordinate < 0) coordinate = 0; \
    top = (Span *)((u32)coordinate * sizeof(Span) + (u32)spans); \
    bottom->right = center_x + (horizontal); \
    bottom->left = center_x - (horizontal); \
    top->right = center_x + (horizontal); \
    top->left = center_x - (horizontal); \
}

static void func_000FD77C(void *image, void *output, int radius, int center_x, int center_y)
{
    TitleImageHeader *source = image;
    s32 x, y, decision, row, coordinate, scanline;
    Span *spans;
    u8 *src_pixels, *dst_pixels;
    s32 span_bytes, bits;

    bits = source->width * source->height * D_801B48A4[source->field03];
    bits /= 8;
    dst_pixels = ((TitleImageHeader *)output)->pixels;
    bzero(dst_pixels, bits);
    if (radius == 0)
        return;
    span_bytes = source->height * sizeof(Span);
    spans = resource_alloc(span_bytes);
    bzero(spans, span_bytes);
    x = 0;
    y = radius;
    decision = 3 - 2 * y;
    while (x <= y) {
        MARK_ROWS(x, y);
        MARK_ROWS(y, x);
        if (decision < 0)
            decision = decision + 4 * x + 6;
        else {
            decision = decision + 4 * (x - y) + 10;
            y--;
        }
        x++;
    }
    for (row = 0; row < source->height; row++) {
        if (spans[row].left < 0)
            spans[row].left = 0;
        if (spans[row].right >= source->width)
            spans[row].right = source->width - 1;
    }
    scanline = 0;
    src_pixels = source->pixels;
    dst_pixels = ((TitleImageHeader *)output)->pixels;
    for (; scanline < source->height; scanline++) {
        s32 offset;
        coordinate = spans[scanline].left;
        offset = scanline * source->width + coordinate;
        for (; coordinate <= spans[scanline].right; offset++, coordinate++)
            dst_pixels[offset] = src_pixels[offset];
    }
    resource_free(spans);
}

#undef MARK_ROWS

void func_000FD9F8(TweenFA5 *tw) {
    f32 mf[4][4];

    switch (tw->state) {
        case 0:
        case 0xFFFD:
        case 0xFFFE:
        case 0xFFFF:
            return;
    }
    {
        CombatDrawCommand *command = gTitleCardDisplayListCursor++;
        command->first = 0xE7000000;
        command->second = 0;
    }
    {
        CombatDrawCommand *command = gTitleCardDisplayListCursor++;
        command->first = 0xE200001C;
        command->second = 0x4041C8;
    }
    {
        CombatDrawCommand *command = gTitleCardDisplayListCursor++;
        command->first = 0xFC119623;
        command->second = 0xFF2FFFFF;
    }
    {
        CombatDrawCommand *command = gTitleCardDisplayListCursor++;
        command->first = 0xFA000000;
        command->second = ((u8)tw->cur[0] << 24) | ((u8)tw->cur[1] << 16) | ((u8)tw->cur[2] << 8) | (u8)tw->cur[3];
    }
    guScaleF(mf, ((TweenDraw *)tw)->field_10, ((TweenDraw *)tw)->field_14, 1.0f);
    mf[3][0] = ((TweenDraw *)tw)->x;
    mf[3][1] = ((TweenDraw *)tw)->y;
    mf[3][2] = 0.0f;
    guMtxF2L(mf, g_active_frame_buffers->matrix_slots[gCardMatrixCount].matrix);
    {
        CombatDrawCommand *command = gTitleCardDisplayListCursor++;
        command->first = 0xDA380000;
        command->second = (u32)g_active_frame_buffers->matrix_slots[gCardMatrixCount++].matrix;
    }
    switch (tw->state) {
        case 1:
            func_000fcd70(((TweenDraw *)tw)->image, 0, 0);
            break;
        case 2:
            func_000FD77C(((TweenDraw *)tw)->image, ((TweenDraw *)tw)->buffers[((TweenDraw *)tw)->buffer_index],
                          ((TweenDraw *)tw)->radius, ((TweenDraw *)tw)->center_x, ((TweenDraw *)tw)->center_y);
            func_000fcd70(((TweenDraw *)tw)->buffers[((TweenDraw *)tw)->buffer_index], 0, 0);
            ((TweenDraw *)tw)->buffer_index ^= 1;
            break;
    }
    {
        CombatDrawCommand *command = gTitleCardDisplayListCursor++;
        command->first = 0xD8380002;
        command->second = 0x40;
    }
    {
        CombatDrawCommand *command = gTitleCardDisplayListCursor++;
        command->first = 0xE7000000;
        command->second = 0;
    }
}

void func_000FDC4C(void *record, void *image, float x, float y, s16 alpha)
{
    SpriteFade *sprite = record;

    sprite->image = image;
    sprite->x = x;
    sprite->y = y;
    sprite->start = 0;
    sprite->duration = 0;
    sprite->elapsed = 0;
    sprite->state = 1;
    sprite->end = alpha;
    sprite->alpha = alpha;
}

void func_000FDC7C(void *record, s16 duration, s16 start, s16 end)
{
    SpriteFade *sprite = record;

    sprite->elapsed = 0;
    sprite->duration = duration;
    sprite->start = start;
    sprite->end = end;
}

extern const s16 D_80186310[][2][4];

static s16 s_halfwords35E4[26] = {
    0, 74, 17, 18, 8, 9, 2722, 10, 105, 255, 255, 255,
    7, 12, 0, 30, 19, 20, 11, 20, 255, 255, 255, 7,
    13, 0,
};

CombatDrawCommand D_801B3618[15] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xDE000000, (u32)&D_80186310[2] },
    { 0xD9000000, 0x00000000 },
    { 0xD9FFFFFF, 0x00200404 },
    { 0xE200001C, 0x00504240 },
    { 0xFCFF99FF, 0xFF31FEFF },
    { 0xE3000C00, 0x00080000 },
    { 0xE2001E01, 0x00000000 },
    { 0xD7000002, 0x80008000 },
    { 0xFA000000, 0x141414FF },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};

u8 D_801B3690[16] = {
    220, 220, 220, 255, 220, 220, 220, 255, 220, 220, 220, 255,
    220, 220, 220, 255,
};

u8 D_801B36A0[8] = { 205, 154, 102, 51, 51, 102, 154, 205 };

u8 D_801B36A8[8] = { 18, 19, 20, 21, 190, 191, 192, 193 };

extern u8 D_800E91D0[];

static const char s_prologue36B0[28] = "@0Palatinean Year 238@1@w@e";

static const char s_prologue36CC[180] =
    "@0The Holy Lodis Empire, located on the@1@2western region of the continent of "
    "Galicia,@3@w@c@0dispatched the Brigade of Radiant Cross@1@2against the "
    "neighboring countries@3@l@e";

static const char s_prologue3780[56] = "@0that rejected the teachings of@1@2Lord Lodis.@3@l@e";

static const char s_prologue37B8[124] =
    "@0The purge and conversion of \"cults\"@1@2by force@1@w@c@0have reached "
    "Nirdam,@1@2the kingdom adjacent to Palatinus.@3@l@e";

static const char s_prologue3834[104] =
    "@0The noble king of Nirdam declared war@1@2against Lodis,@3@w@c@0but was "
    "defeated within a year.@1@l@e";

static const char s_prologue389C[112] =
    "@0After the fall of Nirdam, Lodis Empire@1@2has selected@1@w@c@0kingdom of "
    "Palatinus as the next target.@1@l@e";

static const char s_prologue390C[120] =
    "@0Having witnessed the formidable@1@2strength of Lodis,@3@w@c@0King Procus "
    "surrendered without@1@2much resistance@3@l@e";

static const char s_prologue3984[60] = "@0and signed the peace treaty offered@1@2by Lodis.@3@w@e";

static const char s_prologue39C0[176] =
    "@0While forced to convert religion,@1@2introduce class system and "
    "pledge@3@w@c@0loyalty to Lodis Empire,@1@w@c@0Procus was granted to keep his "
    "position@1@2as the king.@3@l@e";

static const char s_prologue3A70[120] =
    "@0Although supervised by the Triumvirate@1@2sent from Lodis, "
    "Palatinus@3@w@c@0was able to maintain its autonomy.@1@l@e";

static const char s_prologue3AE8[120] =
    "@0Six months later,@1@2Lodis ordered the subjugation of@3@w@c@0the uncivilized "
    "Southern Region@1@2of Palatinus.@3@l@e";

static const char s_prologue3B60[136] =
    "@0The lower class, including the Bolmaukans,@1@2were forced into "
    "labor.@3@w@c@0People of the Eastern Region@1@2who worship Berthe@3@l@e";

static const char s_prologue3BE8[148] =
    "@0and the lower class joined forces to@1@2oppose the oppression,@3@w@c@0but "
    "were unable to overcome the power@1@2of the king backed by Lodis.@3@l@e";

static const char s_prologue3C7C[148] =
    "@0Taking the matter seriously,@1@2the Triumvirate of Lodis deprived@3@w@c@0the "
    "lower class of much rights,@1@2while rewarding the upper class@3@l@e";

static const char s_prologue3D10[100] =
    "@0with previleges to ensure their status...@1@w@2the inane status as the "
    "puppets of Lodis...@3@l@e";

static const char s_prologue3D74[108] =
    "@0It required ten years for a streak of@1@2light to shine through the "
    "dark,@3@w@c@0ominous clouds...@1@l@e";

const char *const D_801B3DE0[16] = {
    s_prologue36B0, s_prologue36CC, s_prologue3780, s_prologue37B8,
    s_prologue3834, s_prologue389C, s_prologue390C, s_prologue3984,
    s_prologue39C0, s_prologue3A70, s_prologue3AE8, s_prologue3B60,
    s_prologue3BE8, s_prologue3C7C, s_prologue3D10, s_prologue3D74,
};

u8 *const D_801B3E20 = D_800E91D0;
