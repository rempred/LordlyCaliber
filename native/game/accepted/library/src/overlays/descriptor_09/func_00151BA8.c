#include "game/ovl09_draw.h"
#include "common/types.h"
#include "game/combat_draw_commands.h"

extern u8 D_802109F8[], D_802107D0[], D_80213648[];
void func_001520E0(void *palette, void *image, u16 width, u16 height, u16 mode);
void func_00151F40(s32 x, s32 y, s32 kind);

void func_00151BA8(s32 x, s32 y)
{
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
    func_001520E0(D_802109F8, D_802107D0, 64, 16, 2);
    func_00151F40(x, y, 24);
}
