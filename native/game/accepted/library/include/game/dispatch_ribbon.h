#ifndef OB64_GAME_DISPATCH_RIBBON_H
#define OB64_GAME_DISPATCH_RIBBON_H

#include "game/ovl06_ribbon.h"
#include "game/combat_draw_commands.h"

typedef struct {
    RibbonVertex *vertices[2];
    RibbonVertex *base;
    u32 vertex_bytes;
    s32 point_index[16];
    s32 percent, selected;
    s32 pairs;
    float middle_x, middle_y, length;
    s32 visible;
    s16 first_x, first_y, last_x, last_y;
    s16 first_angle, last_angle;
    u8 fields78[10];
    u8 tip_style, color_style, shade, growing;
    u8 fields86[2];
} DispatchRibbon;

s32 func_002B58E0(float **point_x, float **point_y, s32 group, s32 entry);
void func_002B7098(float **edges, s32 count, RibbonVertex *vertex, s32 style);
void func_002B7424(float *x, float *y, s32 count, DispatchRibbon *ribbon, s32 width, u8 allocate);
s32 func_00011170(float coordinate);
void func_002B7950(DispatchRibbon *ribbon, CombatDrawCommand **display_list, s32 buffer);
void func_002B7EDC(DispatchRibbon *ribbon, s32 buffer);
void func_002B82E4(DispatchRibbon *ribbon, s32 buffer);

void func_002B8394(DispatchRibbon *ribbon, CombatDrawCommand **list, RibbonMatrix **matrices,
                   s32 buffer, float scale_x, float scale_y);

#endif
