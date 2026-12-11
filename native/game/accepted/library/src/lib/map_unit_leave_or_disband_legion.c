#include "game/army_records.h"
#include "game/map_unit.h"
#include "game/unit_record_lookup.h"

#include "game/unit_cleanup.h"

typedef struct DeploymentUnit {
    u32 flags;
    u8 source_index;
    u8 pad05[0x6F];
    s32 field74;
    u8 pad78[8];
    s32 field80;
    s32 field84;
    u8 pad88[9];
    u8 field91;
    u8 field92;
} RuntimeUnit;

extern u8 D_801969BA[][11];
extern u8 D_801971F1[][25];
extern u8 stage_legion_get_movement_type(u8 *row);

static inline s32 row_index_for_unit(RuntimeUnit *unit)
{
    u32 source_index = unit->source_index;
    s32 row_index;
    for (row_index = 0; row_index < 10; row_index++) {
        LegionRecord *row = &g_legion_records[row_index];
        u32 flags = row->flags;
        s32 slot;
        if (!(flags & 1)) {
            continue;
        }
        if (unit->flags & 8) {
            if (flags & 0x80) {
                continue;
            }
        } else if (!(flags & 0x80)) {
            continue;
        }
        for (slot = 0; slot < 5; slot++) {
            if (row->squads[slot] == source_index) {
                return row_index;
            }
        }
    }
    return -1;
}

static inline s32 slot_index_for_unit(RuntimeUnit *unit)
{
    u32 source_index = unit->source_index;
    s32 row_index;
    for (row_index = 0; row_index < 10; row_index++) {
        LegionRecord *row = &g_legion_records[row_index];
        u32 flags = row->flags;
        s32 slot;
        if (!(flags & 1)) {
            continue;
        }
        if (unit->flags & 8) {
            if (flags & 0x80) {
                continue;
            }
        } else if (!(flags & 0x80)) {
            continue;
        }
        for (slot = 0; slot < 5; slot++) {
            if (row->squads[slot] == source_index) {
                return slot;
            }
        }
    }
    return -1;
}

void map_unit_leave_or_disband_legion(RuntimeUnit *unit)
{
    if (unit->flags & 0x40) {
        s32 row_index = row_index_for_unit(unit);
        LegionRecord *row;
        s32 slot;
        slot_index_for_unit(unit);
        row = &g_legion_records[row_index];
        if (unit->flags & 0x80) {
            row->flags &= ~1;
            D_801971F1[unit->source_index][0] &= ~2;
            for (slot = 0; slot < 5; slot++) {
                u32 source_index = row->squads[slot];
                if (source_index != 0xFF) {
                    MapUnit *member = g_map_unit_ptrs[source_index];
                    func_0010746C(member);
                    member->bytes_90[2] = 0;
                    member->bytes_90[1] = 0;
                    member->words_7c[2] = -1;
                    member->words_7c[1] = -1;
                    member->flags &= ~0x80;
                    member->flags &= ~0x40;
                    member->flags &= ~0x4000;
                    member->flags &= ~0x8000;
                    member->flags &= ~0x10000;
                    member->flags &= ~0x800000;
                    if (slot != 0 && !(member->flags & 8)) {
                        member->flags |= 0x20000000;
                    }
                }
            }
            if (unit->flags & 8) {
                unit->flags |= 0x02000000;
            }
        } else {
            func_0010746C(unit);
            /* Retain the same reset-store order as the member path; KMC uses
               it to break a flags-load/mask scheduling tie. */
            unit->field92 = 0;
            unit->field91 = 0;
            unit->field84 = -1;
            unit->field80 = -1;
            unit->flags &= ~0x80;
            unit->flags &= ~0x40;
            unit->flags &= ~0x4000;
            unit->flags &= ~0x8000;
            unit->flags &= ~0x10000;
            unit->flags &= ~0x800000;
            if (unit->flags & 8) {
                unit->flags |= 0x02000000;
            }
            for (slot = 0; slot < 5; slot++) {
                if (row->squads[slot] == unit->source_index) {
                    s32 shift_slot;
                    for (shift_slot = slot; shift_slot < 5; shift_slot++) {
                        if (shift_slot == 4) {
                            row->squads[4] = 0xFF;
                        } else {
                            row->squads[shift_slot] = row->squads[shift_slot + 1];
                        }
                    }
                    break;
                }
            }
        }
        row->move_type = stage_legion_get_movement_type((u8 *)row);
        {
            s32 new_row_index = func_0012E968(g_map_unit_ptrs[row->squads[0]]);
            s32 count = 0;
            const u8 *cursor = D_801969BA[new_row_index];
            const u8 *end = cursor + 5;
            do {
                count += *cursor++ != 0xFF;
            } while ((s32)cursor < (s32)end);
            row->field_0A = 11 - count;
        }
    }
}
