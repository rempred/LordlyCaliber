#include "game/character_record.h"
extern u8 g_character_roster_order[];

void func_00041fc8(u8 selected)
{
    u8 slot = 0;
    s32 index;

    for (index = 0; index < 100; index++) {
        s32 member = g_character_roster_order[index];
        if ((!member && index != 0) ||
            (!g_player_character_records[member].record.primary_class_id && member != selected) ||
            member > 100) {
            slot = index;
            break;
        }
    }
    g_character_roster_order[slot] = selected;
}
