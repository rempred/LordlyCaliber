#include "common/types.h"
#include "game/character_display_records.h"
#include "game/character_record.h"
#include "game/army_records.h"
#include "game/unit_record_lookup.h"


typedef struct {
    s32 a;
    u8 key;
    u8 pad[3];
    s32 c;
} SortRec;

typedef struct {
    void *record_or_fallback;
    u8 source_id;
    u8 priority;
    u8 record_kind;
    u8 trailing;
} CompactSelectionEntry;


extern u8 g_scenario_resource_containers[];
extern u8 D_801E8564[];
extern u8 D_8018F481;
extern u8 D_801969BA[][11];
extern s8 D_801F1039[];

#define UNIT_GROUP(unit) (((u8 *)(unit))[4])
#define ENTRY_BYTE(entry, offset) (((u8 *)&(entry).a)[offset])
#define LIST_VALUE(list, slot) ((list)[slot])
#define LIST_UNIT_INDEX(list, slot) (((u8 *)&(list)[slot])[3])
#define WRITE_SEPARATOR(entry, empty_priority) { \
    (entry)->source_id = 0xFE; \
    (entry)->record_or_fallback = 0; \
    (entry)->priority = (empty_priority); \
    (entry)->record_kind = 0; \
    (entry)->trailing = 0; \
}

/* Build the compact selection entries for the ordered unit indices. */
u8 func_00159474(SortRec *previous_entries, s32 primary_pool_count,
                 CompactSelectionEntry *entries, DisplayUnit **units)
{
    s32 *ordered_units = ((s32 **)g_scenario_resource_containers)[1];
    void *extra_record = ((void **)g_scenario_resource_containers)[0];
    u32 separator_state = 0;
    u8 source_id = 0;
    s8 list_index;
    s8 entry_index;
    DisplayUnit *priority_unit;

    list_index = 0;
    entry_index = 0;
    for (; LIST_VALUE(ordered_units, list_index) >= 0; list_index++, entry_index++) {
        u8 unit_index = LIST_UNIT_INDEX(ordered_units, list_index);
        s8 member_slot = 0;
        /* Keep the unit slot stride first in KMC's address add. */
        DisplayUnit **initial_slot = (DisplayUnit **)((u32)unit_index * (u32)sizeof(*units) + (u32)units);
        u8 group_id = (*initial_slot)->field_04[0];
        DisplayUnit **unit_slot = initial_slot;
        const u8 *group_members_base = (const u8 *)D_801971F2;
        u32 group_offset = (u32)group_id * sizeof(DisplayGroupRecord);
        const DisplayGroupRecord *group = (const DisplayGroupRecord *)(group_members_base + group_offset);
        s8 pinned_slot;
        DisplayUnit *unit;
        /* Keep the indexed record offset first in both alternate-pool address adds. */
        void *record_data = g_scenario_character_records;

        for (; member_slot < 5; member_slot++) {
            u8 member_index = group->members[member_slot];
            CompactSelectionEntry *entry;

            if (member_index >= 100U) {
                continue;
            }
            if ((*unit_slot)->flags & 8) {
                if (unit_index < 30) {
                    if (!(g_player_character_records[member_index].record.status_flags & 2)) {
                        continue;
                    }
                    entry = (CompactSelectionEntry *)((u32)((s32)entry_index * (s32)(sizeof(*entries))) + (u32)entries);
                    entry->record_or_fallback = &g_player_character_records[member_index].record;
                    {
                        u32 group_source;

                        /* KMC schedules the byte read and kind store before the ID mask. */
                        do {
                            group_source = ((const u8 *)g_squad_records)[group_offset];
                            entry->record_kind = 0;
                        } while (0);
                        source_id = group_source | 0x80;
                    }
                } else {
                    if (!(g_scenario_character_records[member_index].status_flags & 2)) {
                        continue;
                    }
                    if (D_8018F481 == 0x26 && g_scenario_character_records[member_index].primary_class_id == 0x9C &&
                        !(g_map_unit_ptrs[group_id]->flags & 0x01000000)) {
                        entries[entry_index].record_or_fallback = D_801E8564;
                    } else {
                        entries[entry_index].record_or_fallback = (CharacterRecord *)((u32)member_index * (u32)(sizeof(CharacterRecord)) + (u32)record_data);
                    }
                    source_id = ((const u8 *)g_squad_records)[group_offset] | 0x80;
                    entries[entry_index].record_kind = 2;
                }
            } else {
                if (!(g_scenario_character_records[member_index].status_flags & 2)) {
                    continue;
                }
                if (list_index == 0) {
                    separator_state |= 1;
                } else if (!(separator_state & 1)) {
                    WRITE_SEPARATOR(&entries[entry_index], 0xFF)
                    entry_index++;
                    separator_state |= 1;
                }
                if (((D_8018F481 == 0x26) & (group_id == 30)) &&
                    !(g_map_unit_ptrs[30]->flags & 0x01000000)) {
                    entries[entry_index].record_or_fallback = D_801E8564;
                } else {
                    entries[entry_index].record_or_fallback = (CharacterRecord *)((u32)member_index * (u32)(sizeof(CharacterRecord)) + (u32)record_data);
                }
                source_id = ((const u8 *)g_squad_records)[group_offset] & 0x7F;
                entries[entry_index].record_kind = 0;
            }
            break;
        }

        unit = units[unit_index];
        if (unit->flags & 0x40) {
            if (entries[entry_index].record_kind == 2) {
                entries[entry_index].record_kind = 3;
            } else {
                s32 related_index = func_0012E968(unit);
                s8 search_index;

                for (search_index = 0; LIST_VALUE(ordered_units, search_index) >= 0; search_index++) {
                    if (LIST_VALUE(ordered_units, search_index) == D_801969BA[related_index][0]) {
                        break;
                    }
                }
                if (LIST_VALUE(ordered_units, search_index) >= 0) {
                    entries[entry_index].record_kind = 1;
                } else {
                    entries[entry_index].record_kind = 0;
                }
            }
            if (units[unit_index]->flags & 0x80) {
                if (entries[entry_index].record_kind == 2) {
                    entries[entry_index].record_kind = 0x82;
                } else {
                    entries[entry_index].record_kind = 0x80;
                }
            }
        }

        entries[entry_index].source_id = source_id;
        record_data = units[unit_index];
        priority_unit = record_data;
        for (pinned_slot = 0; pinned_slot < 8; pinned_slot++) {
            if (D_801F1039[pinned_slot] == UNIT_GROUP(record_data)) {
                break;
            }
        }
        if (pinned_slot != 8) {
            ENTRY_BYTE(previous_entries[entry_index], 2) = 3;
        } else if (priority_unit->flags & 0x20000) {
            entries[entry_index].priority = 2;
        } else if (priority_unit->flags & 0x2002) {
            entries[entry_index].priority = 1;
        } else {
            entries[entry_index].priority = 0;
        }
        entries[entry_index].trailing = 0;
    }

    if (extra_record != 0) {
        u8 empty_priority = 0xFF;
        CompactSelectionEntry *entry;

        s8 separator_index = entry_index;

        entries[separator_index].source_id = 0xFE;
        entries[separator_index].record_or_fallback = 0;
        entries[separator_index].priority = empty_priority;
        entries[separator_index].record_kind = 0;
        entries[separator_index].trailing = 0;
        entry_index++;
        /* KMC uses the signed record offset as the first address-add operand. */
        entry = (CompactSelectionEntry *)((u32)((s32)(entry_index++) * (s32)sizeof(*entries)) + (u32)entries);
        entry->record_or_fallback = extra_record;
        entry->source_id = 0;
        entry->priority = empty_priority;
        entry->record_kind = 0;
        entry->trailing = 1;
    }
    return entry_index;
}
