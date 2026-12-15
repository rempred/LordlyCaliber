/*
 * Create a player roster member from a template class and level offset.
 * Reserve a soldier slot for class 1 or set up a character and its gear.
 */
#include "game/battle_clash.h"
#include "game/loader_2447a0_entries.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"
#include "game/record_name_selection.h"
#include "game/class_entry.h"

typedef struct LinkValueEntry {
    u16 value;
    u8 field_02;
    u8 count;
} LinkValueEntry;

extern ClassEntry D_80187C40[];
extern u8 D_801936AC;
extern LinkValueEntry g_equipment_inventory[];
extern void bzero(void *, int);
extern u8 character_find_unused_roster_number(void);
extern s32 inventory_find_equipment_index(s32 value);
extern void character_add_to_roster_order(u8 index);

/* Each site has the same native inline update, including the bounded free-entry
 * scan. Keep the default and selected values as separate actual updates. */
#define ADD_VALUE(value_) {                                                   \
    u32 entry_index = inventory_find_equipment_index((u16)(value_));                            \
    if ((u16)entry_index < 0x116) {                                          \
        u32 count = g_equipment_inventory[(u16)entry_index].count;                        \
        if (count < 99) {                                                    \
            g_equipment_inventory[(u16)entry_index].count = count + 1;                    \
        }                                                                   \
    } else {                                                                \
        for (entry_index = 0; (u16)entry_index < 0x116; entry_index++) {       \
            if (g_equipment_inventory[(u16)entry_index].value == 0) {                     \
                g_equipment_inventory[(u16)entry_index].value = (value_);                 \
                g_equipment_inventory[(u16)entry_index].count = 1;                        \
                break;                                                      \
            }                                                               \
        }                                                                   \
    }                                                                       \
}

#define APPLY_VALUE(getter_, equipment_field_) {                            \
    value = getter_(record->record.primary_class_id,                       \
                    record->record.secondary_class_id);                    \
    if ((u16)value != 0) {                                                   \
        ADD_VALUE(value);                                                   \
        if (record->record.equipment_field_ == (u16)value) {                \
            record->record.equipment_field_ = 0;                            \
        }                                                                   \
    }                                                                       \
    {                                                                       \
        /* Test before assigning the persistent value, preserving the        \
         * compiler's scheduled copy in the lookup call's delay slot. */     \
        u32 selected_value = record->record.equipment_field_;              \
        if ((u16)selected_value != 0) {                                      \
            value = selected_value;                                         \
            ADD_VALUE(value);                                               \
        }                                                                   \
    }                                                                       \
}

/* Reserve a class-1 pool entry or initialize a new 0x38-byte character. */
/* Both final inputs are consumed as bytes. Their widths also preserve the
 * compiler's initial argument lifetimes and saved-register allocation. */
u32 func_00249290(u16 class_id, u16 *equipment_overrides, s8 level_offset, u8 apply_extra_setup)
{
    CharacterRecord56 *record;
    u32 index;
    u32 value;

    if (class_id == 1) {
        u8 remaining;
        for (index = 0; (u8)index < 0x78; index++) {
            if (g_player_soldier_pool.hp[(u8)index] == 0) {
                g_player_soldier_pool.hp[(u8)index] = g_player_soldier_pool.max_hp;
                break;
            }
        }
        remaining = 200 - g_player_soldier_pool.total_count;
        if ((u8)remaining >= 3) {
            g_player_soldier_pool.total_count += 3;
        } else {
            u32 previous = g_player_soldier_pool.reserve_count;
            g_player_soldier_pool.total_count = 200;
            previous += 0xFD;
            g_player_soldier_pool.reserve_count = remaining + previous;
        }
        return (u8)(index + 0x64);
    }

    for (index = 1; (u8)index < 100; index++) {
        if (g_player_character_records[(u8)index].record.primary_class_id == 0) {
            break;
        }
    }
    record = &g_player_character_records[(u8)index];
    bzero(record, 0x38);
    record->field_34 = character_find_unused_roster_number();
    record->record.primary_class_id = class_id;
    record->record.secondary_class_id = D_80187C40[class_id].related_class_19;
    if (record->record.secondary_class_id == 0) {
        record->record.secondary_class_id = record->record.primary_class_id;
    }
    record->record.level = D_801936AC + level_offset + 1;
    if (equipment_overrides != 0) {
        record->record.equipment_slot_0 = equipment_overrides[0];
        record->record.equipment_slot_1 = equipment_overrides[1];
        record->record.equipment_slot_2 = equipment_overrides[2];
        record->record.equipment_slot_3 = equipment_overrides[3];
    }

    APPLY_VALUE(class_get_default_equipment_slot_0, equipment_slot_0);
    APPLY_VALUE(class_get_default_equipment_slot_1, equipment_slot_1);
    APPLY_VALUE(class_get_default_equipment_slot_2, equipment_slot_2);
    APPLY_VALUE(class_get_default_equipment_slot_3, equipment_slot_3);
    character_init_stats_to_level(&record->record, record->record.level);
    if ((u8)apply_extra_setup == 1) {
        func_00248C20(record);
    }
    character_assign_name(0, (u8)index);
    character_add_to_roster_order((u8)index);
    return (u8)index;
}
