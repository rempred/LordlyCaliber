#include "common/types.h"
#include "game/army_records.h"

void army_remove_character_from_squads(u8 character_index)
{
    s16 unit_index, slot;
    s16 selected_unit = 0;
    for (unit_index = 0; unit_index < 30; ++unit_index) {
        for (slot = 0; slot < 5; ++slot) {
            if (g_squad_records[unit_index].members[slot] == character_index) {
                g_squad_records[unit_index].flags &= ~4;
                if (slot != 0) {
                    g_squad_records[unit_index].members[slot] = 0;
                    g_squad_records[unit_index].positions[slot] = 0;
                    return;
                }
                g_squad_records[unit_index].flags &= ~1;
                if (g_squad_records[unit_index].flags & 2) {
                    selected_unit = unit_index;
                    break;
                }
                return;
            }
        }
    }
    for (unit_index = 0; unit_index < 6; ++unit_index) {
        for (slot = 0; slot < 5; ++slot) {
            if (g_legion_records[unit_index].squads[slot] == selected_unit) {
                g_legion_records[unit_index].flags &= ~4;
                if (slot == 0) {
                    g_legion_records[unit_index].flags &= ~1;
                    return;
                }
                for (; slot < 4; ++slot) {
                    g_legion_records[unit_index].squads[slot] = g_legion_records[unit_index].squads[slot + 1];
                }
                g_legion_records[unit_index].squads[slot] = 0xFF;
                break;
            }
        }
    }
}
