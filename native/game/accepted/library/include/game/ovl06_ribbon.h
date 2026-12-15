#ifndef OB64_GAME_OVL06_RIBBON_H
#define OB64_GAME_OVL06_RIBBON_H

#include "common/types.h"

typedef struct { u32 w0, w1; } RibbonGfx;
typedef struct { s32 m[16]; } RibbonMatrix;
typedef struct {
    s16 x, y, z;
    u16 flag;
    s16 s, t;
    u8 color[4];
} RibbonVertex;
typedef struct {
    RibbonVertex *vertices[2];
    RibbonVertex *base;
    u32 vertex_bytes;
    s32 point_index[16];
    s32 percent, selected, pairs;
    float middle_x, middle_y, length;
    s32 visible;
    s16 step;
    s16 first_x, first_y, last_x, last_y;
    s16 first_angle, last_angle;
    u8 reserved7A[0xA];
    u8 style, shade, growing, reserved87;
    s16 elapsed, duration, color[4], start_color[4], end_color[4];
} Ribbon;
typedef struct { s16 count[5]; } RibbonTipSizes;
extern const RibbonTipSizes D_801B4C78;

void func_000ff018(float *x, float *y, s32 count, Ribbon *ribbon, s32 width, u8 allocate);
void func_000ff894(Ribbon *ribbon, s32 buffer);
void func_000ff6a4(Ribbon *ribbon, RibbonGfx **list, s32 buffer);

void func_000ffdfc(Ribbon *ribbon, RibbonGfx **display_list, RibbonMatrix **matrices, s32 buffer);
Ribbon *func_00100080(float *x, float *y, s32 count, s32 percent, s32 style,
                      s32 start_extended, s32 shade, s16 step, s16 *color);

#endif
