#include "game/ovl09_draw.h"
#include "game/ovl16_rectangle.h"
#include "game/scenario_loader_draw.h"

#define DRAW_EDGE(x, y, right, bottom, texture_s) { \
    OVL16_GFX(0xE7000000, 0); \
    OVL16_RECT(x, y, right, bottom, texture_s, 0, 1024, 1024); \
    OVL16_GFX(0xE7000000, 0); \
}

void func_001546C8(s32 left, s32 top, s32 right, s32 bottom)
{
    OVL16_GFX(0xE7000000, 0);
    func_001520E0(D_801F36C0, D_801F0B90, 16, 8, 7);
    DRAW_EDGE(left, top, right - 8, top + 8, 256);
    DRAW_EDGE(left, top, left + 8, bottom, 256);
    DRAW_EDGE(right - 8, top, right, bottom, 0);
    OVL16_GFX(0xFD500000, (u32)(D_801F0B90 + 64));
    OVL16_GFX(0xF5500000, 0x0708C240);
    OVL16_GFX(0xE6000000, 0);
    OVL16_GFX(0xF3000000, 0x0701F800);
    OVL16_GFX(0xE7000000, 0);
    OVL16_GFX(0xF5400200, 0x8C240);
    OVL16_GFX(0xF2000000, 0x3C01C);
    DRAW_EDGE(left, bottom - 8, right, bottom, 256);
    DRAW_EDGE(right - 8, bottom - 8, right, bottom, 0);
}
