#include "game/descriptor_15_image_state.h"
#include "game/combat_draw_commands.h"

u32 func_001CE114(s32 size, u32 width, s32 height);

extern CombatDrawCommand D_801B8500[];

void func_001D8ACC(void)
{
    Descriptor15ImageState *state = D_801B848C;
    SizeCE *image = (SizeCE *)state->prefix;

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B8500);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)((u8 *)image + (func_001CE114(1, image->w, image->h) + 8)));
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_001CF3AC(image, 160 - (image->w >> 1), 160);
    image = (SizeCE *)(state->prefix + 0x1000);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)((u8 *)image + (func_001CE114(0, image->w, image->h) + 8)));
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_001CF3AC(image, 205, 147);
    COMBAT_DRAW_PAIR(0xD7000000, 0);
}
