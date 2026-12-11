#include "game/army_records.h"
#include "game/map_unit.h"

typedef struct {
    u32 high : 24;
    u32 b7 : 1;
    u32 b6 : 1;
    u32 b5 : 1;
    u32 b4 : 1;
    u32 b3 : 1;
    u32 b2 : 1;
    u32 b1 : 1;
    u32 b0 : 1;
} UnitFlagBits;

extern u8 D_801971F1[][25];
extern int stage_squad_get_movement_type(u8 *record);
extern s32 army_resolve_squad_movement_type(u8, u8, u8, u8, u8);

void func_00129268(void)
{
    s32 row_index;

    for (row_index = 0; row_index < g_map_unit_active_count; row_index++) {
        MapUnit *unit = g_map_unit_ptrs[row_index];
        UnitFlagBits *bits = (UnitFlagBits *)&unit->flags;
        if (bits->b4) {
            if (!bits->b0) {
                bits->b6 = 0;
                bits->b7 = 0;
                D_801971F1[unit->squad_index][0] &= ~2;
            }
        }
    }

    row_index = 0;
    do {
        LegionRecord *row = &g_legion_records[row_index];
        /* One real counter is reused by the mutually exclusive unit scans.
         * Sharing its scope preserves the pinned compiler's register allocation. */
        s32 unit_index;
        u8 values[5];
        s32 slot;

        if (row->flags & 1) {

            for (slot = 0; slot < 5; slot++) {
                u8 member_id = row->squads[slot];
                if (member_id == 0xFF) {
                    values[slot] = 0;
                } else {
                    values[slot] = stage_squad_get_movement_type((u8 *)&g_squad_records[member_id]);
                }
            }
            row->move_type = army_resolve_squad_movement_type(values[0], values[1], values[2],
                                           values[3], values[4]);

            if (!(row->flags & 0x80)) {
                register s32 scan_slot;
                for (scan_slot = 0; scan_slot < 5; scan_slot++) {
                    s32 member_id = row->squads[scan_slot];
                    if (member_id == 0xFF) {
                        continue;
                    }
                    for (unit_index = 0; unit_index < g_map_unit_active_count; unit_index++) {
                        MapUnit *unit = g_map_unit_ptrs[unit_index];
                        u32 flags = unit->flags;
                        if (!(flags & 8) || unit->squad_index != member_id) {
                            continue;
                        }
                        unit->flags = flags | 0x40;
                        if (scan_slot == 0) {
                            unit->flags = flags | 0xC0;
                            D_801971F1[unit->squad_index][0] |= 2;
                            if (D_801971F1[unit->squad_index][0] & 4) {
                                row->flags |= 4;
                            } else {
                                row->flags &= ~4;
                            }
                        } else {
                            D_801971F1[unit->squad_index][0] &= ~2;
                        }
                        break;
                    }
                }
            } else {
                register s32 scan_slot;
                for (scan_slot = 0; scan_slot < 5; scan_slot++) {
                    s32 member_id = row->squads[scan_slot];
                    if (member_id == 0xFF) {
                        continue;
                    }
                    for (unit_index = 0; unit_index < g_map_unit_active_count; unit_index++) {
                        MapUnit *unit = g_map_unit_ptrs[unit_index];
                        u32 flags = unit->flags;
                        if ((flags & 8) || unit->squad_index != member_id) {
                            continue;
                        }
                        unit->flags = flags | 0x40;
                        if (scan_slot == 0) {
                            unit->flags = flags | 0xC0;
                            D_801971F1[unit->squad_index][0] |= 2;
                            if (D_801971F1[unit->squad_index][0] & 4) {
                                row->flags |= 4;
                            } else {
                                row->flags &= ~4;
                            }
                        } else {
                            D_801971F1[unit->squad_index][0] &= ~2;
                        }
                        break;
                    }
                }
            }
        }
        row_index++;
    } while (row_index < 10);
}
