#include "common/types.h"
#include "common/syncprintf.h"
#include "game/character_display_records.h"
#include "game/character_record.h"
#include "game/scenario_source_record.h"


typedef struct {
    s32 a;
    u8 key;
    u8 pad[3];
    s32 c;
} SortRec;

extern u8 *D_80213778;
extern const char D_80214D30[];
extern u8 D_8018F481;
extern u8 D_801E8564[];
extern s8 D_801F1039[];
extern u8 g_func_001957D0_active_source_ids[];

void func_00159A90(SortRec *list, s16 n);

#define UNIT_GROUP(unit) (((u8 *)(unit))[4])
#define FIRST_POOL_COUNT (D_80213778[0x5F7])
#define SECOND_POOL_END (D_80213778[0x5F8])
#define ENTRY_BYTE(entry, offset) (((u8 *)&(entry).a)[offset])

/* Build and sort the display list of eligible units in both record pools. */
u8 func_001587DC(DisplayUnit **units, s32 unit_count, SortRec *entries)
{
    u8 written_slot = 0;
    u8 source_id = 0;
    s8 unit_index;
    s8 slot_index;

    FIRST_POOL_COUNT = 0;
    unit_index = 0;
    SECOND_POOL_END = 30;

    for (; unit_index < unit_count; unit_index++) {
        DisplayUnit *unit = units[unit_index];
        u32 flags;
        u8 group_id;
        s8 pinned_slot;
        DisplayUnit *pinned_unit;

        if ((unit->flags & 0x11) != 0x11) {
            continue;
        }
        if (unit->flags & 0x1000) {
            continue;
        }
        if ((unit->flags & 0x820) != 0x20) {
            continue;
        }

        group_id = UNIT_GROUP(unit);
        for (slot_index = 0; slot_index < 5; slot_index++) {
            u8 member_index = g_func_001957D0_source_records[group_id].field_02[slot_index];

            if (member_index >= 100U) {
                continue;
            }

            flags = units[unit_index]->flags;
            if (flags & 8) {
                if (unit_index < 30) {
                    if (!(D_80193BC0[member_index].record.status_flags & 2)) {
                        continue;
                    }
                    entries[FIRST_POOL_COUNT].c = (s32)&D_80193BC0[member_index].record;
                    if (entries[FIRST_POOL_COUNT].c == 0) {
                        func_00023940(D_80214D30, unit_index);
                    }
                    source_id = g_func_001957D0_source_records[group_id].field_00 | 0x80;
                    written_slot = FIRST_POOL_COUNT++;
                    ENTRY_BYTE(entries[(s8)written_slot], 3) = 0;
                } else {
                    if (!(D_80195560[member_index].status_flags & 2)) {
                        continue;
                    }
                    entries[FIRST_POOL_COUNT].c = (s32)&D_80195560[member_index];
                    if (entries[FIRST_POOL_COUNT].c == 0) {
                        func_00023940(D_80214D30, unit_index);
                    }
                    source_id = g_func_001957D0_source_records[group_id].field_00 | 0x80;
                    written_slot = FIRST_POOL_COUNT++;
                    ENTRY_BYTE(entries[(s8)written_slot], 3) = 2;
                }
            } else {
                if (!(D_80195560[member_index].status_flags & 2)) {
                    continue;
                }
                if (((D_8018F481 == 0x26) & (group_id == 30)) && !(flags & 0x01000000)) {
                    entries[SECOND_POOL_END].c = (s32)D_801E8564;
                } else {
                    entries[SECOND_POOL_END].c = (s32)&D_80195560[member_index];
                }
                if (entries[SECOND_POOL_END].c == 0) {
                    func_00023940(D_80214D30, unit_index);
                }
                source_id = g_func_001957D0_source_records[group_id].field_00 & 0x7F;
                written_slot = SECOND_POOL_END++;
                ENTRY_BYTE(entries[(s8)written_slot], 3) = 0;
            }
            break;
        }

        pinned_unit = units[unit_index];
        for (pinned_slot = 0; pinned_slot < 8; pinned_slot++) {
            if (D_801F1039[pinned_slot] == UNIT_GROUP(pinned_unit)) {
                break;
            }
        }
        if (pinned_slot != 8) {
            ENTRY_BYTE(entries[(s8)written_slot], 2) = 3;
        } else if (pinned_unit->flags & 0x20000) {
            ENTRY_BYTE(entries[(s8)written_slot], 2) = 2;
        } else if (pinned_unit->flags & 0x2002) {
            ENTRY_BYTE(entries[(s8)written_slot], 2) = 1;
        } else {
            ENTRY_BYTE(entries[(s8)written_slot], 2) = 0;
        }
        ENTRY_BYTE(entries[(s8)written_slot], 0) = unit_index;
        ENTRY_BYTE(entries[(s8)written_slot], 1) = source_id;
        entries[(s8)written_slot].key = g_func_001957D0_active_source_ids[group_id];
    }

    func_00159A90(entries, FIRST_POOL_COUNT);
    func_00159A90(entries + 30, SECOND_POOL_END - 30);
    slot_index = FIRST_POOL_COUNT;
    for (unit_index = 30; unit_index < SECOND_POOL_END; unit_index++, slot_index++) {
        entries[slot_index] = entries[unit_index];
    }
    SECOND_POOL_END = slot_index;
    return slot_index;
}
