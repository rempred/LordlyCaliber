#include "game/scenario_19c760.h"
#include "game/scenario_item_views.h"
#include "game/map_unit.h"
#include "game/unit_record_lookup.h"

extern u8 D_801969BA[][11];

int func_001A11F8(int unit_index, int other_index)
{
    u8 *members = D_801969BA[func_0012E968(g_map_unit_ptrs[unit_index])];
    u8 *slots = D_801971F2[unit_index].members;
    u8 large_count = 0, member_count = 0;
    int slot;
    int has_large;

    for (slot = 0; slot < 5; slot++) {
        if (slots[slot] >= 100)
            large_count++;
        if (slot != 0 && members[slot] != 255)
            member_count++;
    }
    if (large_count <= member_count) {
        if (other_index < 0) return 0;
        slots = D_801971F2[other_index].members;
        has_large = 0;
        for (slot = 0; slot < 5; slot++) {
            if (slots[slot] >= 100)
                has_large = 1;
        }
        return has_large * 2;
    }
    return 1;
}
