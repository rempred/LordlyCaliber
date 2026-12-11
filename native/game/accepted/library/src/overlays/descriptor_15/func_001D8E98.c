#include "game/descriptor_15_image_state.h"
#include "game/combat_draw_commands.h"

extern CombatDrawCommand D_801B8568[];
u32 func_001CE114(s32 size, u32 width, s32 height);

void func_001D8E98(void)
{
    SizeCE *image = D_801B848C->images[1];

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B8568);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)((u8 *)image + (func_001CE114(image->unk0[3], image->w, image->h) + 8)));
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_001CF3AC(image, 0, 0);
    COMBAT_DRAW_PAIR(0xD7000000, 0);
}
