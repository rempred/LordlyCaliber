#include "game/character_record.h"
extern u8 D_80197710[];

void func_00041fc8(u8 selected)
{
    u8 slot = 0;
    s32 index;

    for (index = 0; index < 100; index++) {
        s32 member = D_80197710[index];
        if ((!member && index != 0) ||
            (!D_80193BC0[member].record.primary_class_id && member != selected) ||
            member > 100) {
            slot = index;
            break;
        }
    }
    D_80197710[slot] = selected;
}
