#include "game/army_records.h"
#include "game/map_unit.h"
#include "game/unit_record_lookup.h"

#include "game/unit_cleanup.h"

typedef float f32;
typedef struct RuntimeUnit RuntimeUnit;

#define FIELD(object, type, offset) (*(type *)((u8 *)(object) + (offset)))

extern u8 g_item_inventory[];
extern u16 D_8019532C[], g_player_soldier_hp_table[];
extern u32 func_0014F300(s32 source_word);
extern s32 map_unit_find_legion_slot(void *unit);
extern int stage_squad_get_movement_type(u8 *record);
extern s32 army_resolve_squad_movement_type(u8, u8, u8, u8, u8);
extern void func_00128E80(void);

void map_unit_defeat_and_cleanup(RuntimeUnit *unit)
{
    u8 values[5];
    SquadRecord *source_record;
    s32 slot;
    /* The member cleanup and item comparison reuse a word in disjoint phases.
     * Separate locals rotate the pinned compiler's first-loop temporaries. */
    s32 value;

    if ((FIELD(unit, u32, 0) & 0x00020000) != 0)
        FIELD(unit, u32, 0) &= ~0x00020000U;
    source_record = &g_squad_records[FIELD(unit, u8, 4)];
    source_record->flags &= ~4;
    for (slot = 0; slot < 5; ++slot) {
        u8 *entry = (u8 *)source_record + slot;
        value = entry[2];
        if (value == 0)
            continue;
        if (value >= 100) {
            entry[2] = 0;
            if (FIELD(unit, u8, 4) >= 30)
                D_8019532C[value] = 0;
            else
                g_player_soldier_hp_table[value] = 0;
        } else {
            if (FIELD(unit, u8, 4) >= 30) {
                u8 *class_row = (u8 *)0x80190000 + value * 52;
                *(u16 *)(class_row + 0x5578) = 0;
            } else {
                u8 *class_row = (u8 *)0x80190000 + value * 56;
                *(u16 *)(class_row + 0x3BD8) = 0;
            }
        }
    }
    if (FIELD(unit, u8, 4) < 30) {
        s32 count = (u16)func_0014F300(FIELD(unit, u8, 4));
        for (slot = 0; slot < count; ++slot) {
            u8 *carried = (u8 *)source_record + slot;
            s32 item = carried[13];
            if (item != 0) {
                u8 *inventory, *end;
                s32 offset;
                /* Keep the copied byte value before the pointer setup, then
                 * the offset before the end: this preserves the retail schedule. */
                value = item;
                inventory = g_item_inventory + 2;
                offset = 0;
                end = inventory + 160;
                do {
                    if (*(u16 *)((u8 *)0x80190000 + offset + 0x3AC0) == value) {
                        if (*inventory != 0)
                            --*inventory;
                        break;
                    }
                    inventory += 4;
                    offset += 4;
                } while ((s32)inventory < (s32)end);
                {
                    u8 *clear_entry = (u8 *)source_record + slot;
                    clear_entry[13] = 0;
                }
            }
        }
    }
    if ((FIELD(unit, u32, 0) & 0x40) != 0) {
        s32 row_index = func_0012E968(unit);
        s32 selector = map_unit_find_legion_slot(unit);
        LegionRecord *row = &g_legion_records[row_index];
        if ((FIELD(unit, u32, 0) & 0x80) != 0) {
            row->flags &= ~5;
            g_squad_records[FIELD(unit, u8, 4)].flags &= ~2;
            for (slot = 0; slot < 5; ++slot) {
                s32 source = *(u8 *)((u32)row + slot + 2);
                MapUnit *other;
                if (source == 0xFF)
                    continue;
                other = g_map_unit_ptrs[source];
                other->flags &= ~0x80U;
                other->flags &= ~0x40U;
                other->flags &= ~0x4000U;
                other->flags &= ~0x8000U;
                other->flags &= ~0x10000U;
                if ((other->flags & 8) == 0) {
                    if (slot != 0)
                        other->flags |= 0x20000000;
                } else {
                    func_0010746C(other);
                    other->flags |= 0x00800000;
                    other->dest_pos[0] = other->pos[0];
                    other->dest_pos[1] = other->pos[1];
                    other->dest_pos[2] = other->pos[2];
                    other->home_tile = other->map_cell;
                }
            }
        } else {
            switch (selector) {
            case 1:
                row->squads[1] = row->squads[3];
                row->squads[3] = 0xFF;
                break;
            case 2:
                row->squads[2] = row->squads[4];
                row->squads[4] = 0xFF;
                break;
            case 3:
                row->squads[3] = 0xFF;
                break;
            case 4:
                row->squads[4] = 0xFF;
                break;
            }
            FIELD(unit, u32, 0) &= ~0x40U;
            FIELD(unit, u32, 0) &= ~0x4000U;
            FIELD(unit, u32, 0) &= ~0x8000U;
            FIELD(unit, u32, 0) &= ~0x10000U;
            /* The classifier consumes five scratch bytes, not rewritten row IDs. */
            for (slot = 0; slot < 5; ++slot) {
                u8 *entry = (u8 *)((u32)row + slot);
                s32 source = entry[2];
                if (source == 0xFF)
                    values[slot] = 0;
                else
                    values[slot] = stage_squad_get_movement_type((u8 *)&g_squad_records[source]);
            }
            row->move_type = army_resolve_squad_movement_type(values[0], values[1], values[2], values[3], values[4]);
            row->field_0A = 11 - func_0012E8EC(g_map_unit_ptrs[row->squads[0]]);
        }
    } else {
        FIELD(unit, u8, 0x91) = 0;
        FIELD(unit, u8, 0x92) = 0;
        FIELD(unit, u8, 0x90) = 0;
        FIELD(unit, u8, 0x98) = 0;
        FIELD(unit, f32, 0x9C) = -1.0f;
    }
    func_00128E80();
}
