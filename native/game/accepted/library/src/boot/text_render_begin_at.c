#include "game/rdp_setup_displaylist.h"

extern Gfx **D_800B17B0;
extern Gfx D_800A96C8[], D_800A9790[];
extern s16 D_800B17B4, D_800B17B6, D_800B17B8, D_800B17BA;
extern s16 D_800B17BC, D_800B17BE, D_800B17C0;
extern u8 D_800B17C2, D_800A96C0;

void text_render_begin_at(s16 x, s16 y)
{
    Gfx **cursor = D_800B17B0;
    Gfx *command;
    D_800B17B4 = D_800B17B6 = D_800B17B8 = D_800B17BA =
        D_800B17BC = D_800B17BE = D_800B17C0 = 0;
    D_800B17C2 = 0xFF;
    D_800A96C0 = 0;
    command = (*cursor)++;
    command->w0 = 0xDE000000;
    command->w1 = (u32)D_800A96C8;
    D_800B17B4 = x;
    D_800B17B6 = y;
}

static void func_0001078C(void)
{
    Gfx *command = (*D_800B17B0)++;
    command->w0 = 0xDE000000;
    command->w1 = (u32)D_800A9790;
}
