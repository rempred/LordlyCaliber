#include "game/army_records.h"
#include "game/map_unit.h"
#include "game/scenario_19c760.h"
#include "game/scenario_item_views.h"
#include "game/unit_record_lookup.h"

extern int stage_squad_get_movement_type(u8 *group);
extern u8 stage_legion_get_movement_type(u8 *record);
extern int D_8021B508, D_801F3658;
extern u8 D_8021B4D6, D_8021B45C, D_8021B4A8[], D_8021B4C0[];

void func_001A1B38(void)
{
    int slots[2], groups[2], replacements[2];
    u8 members[2], positions[2], new_positions[2];
    int side, slot;
    u8 old_member, old_type;
    members[0] = D_8021B4A8[D_8021B508];
    members[1] = D_8021B4A8[D_8021B4D6];
    positions[0] = D_8021B508;
    positions[1] = D_8021B4D6;
    if (D_8021B508 < 9) groups[0] = D_8021B45C;
    else if (D_8021B508 < 18) {
        groups[0] = D_801F3658;
        positions[0] = D_8021B508 - 9;
    } else groups[0] = -1;
    if (D_8021B4D6 < 9) groups[1] = D_8021B45C;
    else if (D_8021B4D6 < 18) {
        groups[1] = D_801F3658;
        positions[1] -= 9;
    } else groups[1] = -1;

    for (side = 0; side < 2; side++) {
        slots[side] = -1;
        for (slot = 0; slot < 5; slot++) {
            if (groups[side] < 0) continue;
            if (groups[0] == groups[1]) {
                if (members[side]) {
                    if (D_801971F2[groups[side]].members[slot] != members[side]) continue;
                    slots[side] = slot;
                    replacements[side] = -1;
                    new_positions[side] = positions[1 - side];
                } else slots[side] = -1;
            } else if (members[side]) {
                if (D_801971F2[groups[side]].members[slot] != members[side]) continue;
                slots[side] = slot;
                replacements[side] = members[1 - side];
                if (!members[1 - side]) new_positions[side] = 0;
                else new_positions[side] = positions[side];
            } else {
                if (D_801971F2[groups[side]].members[slot]) continue;
                slots[side] = slot;
                replacements[side] = members[1 - side];
                new_positions[side] = positions[side];
            }
            break;
        }
    }
    for (side = 0; side < 2; side++) {
        if (slots[side] != -1) {
            if (replacements[side] >= 0)
                D_801971F2[groups[side]].members[slots[side]] = replacements[side];
            D_801971F2[groups[side]].positions[slots[side]] = new_positions[side];
        }
    }
    old_member = D_8021B4A8[D_8021B4D6];
    old_type = D_8021B4C0[D_8021B4D6];
    D_8021B4A8[D_8021B4D6] = D_8021B4A8[D_8021B508];
    D_8021B4C0[D_8021B4D6] = D_8021B4C0[D_8021B508];
    D_8021B4A8[D_8021B508] = old_member;
    D_8021B4C0[D_8021B508] = old_type;

    for (side = 0; side < 2; side++) {
        if (groups[side] >= 0) {
            MapUnit *unit;
            g_squad_records[groups[side]].field_18 = stage_squad_get_movement_type((u8 *)&g_squad_records[groups[side]]);
            unit = g_map_unit_ptrs[groups[side]];
            unit->unit_kind = g_squad_records[groups[side]].field_18;
            if (unit->flags & 0x40) {
                LegionRecord *record = &g_legion_records[func_0012E968(unit)];
                record->move_type = stage_legion_get_movement_type((u8 *)record);
            }
        }
    }
}
