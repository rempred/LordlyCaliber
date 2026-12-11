#include "game/descriptor_15_image_slots.h"
#include "game/combat_draw_commands.h"

extern CombatDrawCommand D_801B9770[];

void func_001E988C(s32 index, s32 alpha)
{
    SizeCE *image;

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B9770);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | alpha);
    image = D_801BA5E0[index];
    func_001CEE8C(image, 0, 0, image->w, image->h, 0, 0);
}
