#include "common/types.h"
#include "game/ovl14_scene.h"

#include "game/combat_draw_commands.h"

extern u8 D_8022A7D0[];
void func_002AEFB8(void);

void func_00281AE0(int slot)
{
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDC080008, (u32)D_8022A7D0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000060, 0x004FC360);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_002AEFB8();
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
