#include "common/types.h"
#include "game/boot_display_frame_buffers.h"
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

extern s32 D_801B48A4[];
extern CombatDrawCommand *gTitleCardDisplayListCursor;
extern u16 gCardMatrixCount;

void *func_000016C4(void *p);
void *resource_alloc(u32 bytes);
void *resource_free(void *allocation);
void memset_00023780(void *destination, int bytes);
void func_00028F60(f32 mf[4][4], f32 x, f32 y, f32 z);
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
            func_000016C4(tw->bufA);
            func_000016C4(tw->bufB);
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
    memset_00023780(dst_pixels, bits);
    if (radius == 0)
        return;
    span_bytes = source->height * sizeof(Span);
    spans = resource_alloc(span_bytes);
    memset_00023780(spans, span_bytes);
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
    func_00028F60(mf, ((TweenDraw *)tw)->field_10, ((TweenDraw *)tw)->field_14, 1.0f);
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
