#include "game/scenario_19c760.h"
#include "game/scenario_item_views.h"

extern u8 D_801971FC[][25], D_8021B45D[][5];
extern u8 D_8021B45C, D_801F365B;

void func_001A2580(void)
{
    int side, slot, other_slot;
    for (side = 0; side < 2; side++) {
        u8 index = !side ? D_8021B45C : D_801F365B;
        u8 missing = 0;
        for (slot = 1; slot < 5; slot++) {
            u8 member = D_801971F2[index].members[slot];
            if ((member == 0) | (member >= 100))
                continue;
            for (other_slot = 1; other_slot < 5; other_slot++) {
                if (member == D_8021B45D[side][other_slot])
                    break;
            }
            if (other_slot >= 5)
                missing++;
        }
        if (missing)
            D_801971FC[index][0] /= 2 * missing;
    }
}
