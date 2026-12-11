#include "game/character_equipment_preview.h"

/* Sum equipment stat adjustments for the current equipment preview. */
s16 army_org_sum_preview_stat_bonus(s32 table_mode, s32 character_index, s32 stat_index)
{
    s32 total = 0;
    s32 slot;
    u8 original_index = character_index;
    CharacterRecord *checked_character;
    u8 primary_value;
    volatile u8 class_ids[2];
    volatile u8 *primary_class_out;
    s32 selected_mode;
    s32 adjustment_index;
    s32 army_offset;
    s32 scenario_offset;
    u32 army_base;
    u32 equipment_selector_base;
    const EquipmentStatAdjustment *adjustment_base;
    const EquipmentStatAdjustment *adjustment_table;

    /* Keep the checked index and then its record address in the same temporary for KMC. */
    character_index &= -(original_index < CHARACTER_TABLE_CAPACITY);
    /* Retail writes both class bytes to the stack, even though this sum does not read them. */
    primary_class_out = &class_ids[0];
    if ((u8)table_mode == 0) {
        character_index = (s32)&g_player_character_records[(u8)character_index].record;
    } else {
        character_index = (s32)&g_scenario_character_records[(u8)character_index];
    }

    checked_character = (CharacterRecord *)character_index;
    slot = 1;
    selected_mode = table_mode & 0xFF;
    army_offset = original_index * sizeof(CharacterRecord56);
    army_base = (u32)g_player_character_records;
    primary_value = checked_character->primary_class_id;
    scenario_offset = original_index * sizeof(CharacterRecord);
    equipment_selector_base = (u32)g_army_org_default_equipment_getters - sizeof(EquipmentSelector);
    adjustment_index = stat_index & 0xFF;
    adjustment_base = table_000dbcd0.stat;
    adjustment_table = &adjustment_base[adjustment_index];
    *primary_class_out = primary_value;
    class_ids[1] = checked_character->secondary_class_id;

    do {
        u32 equipment_id;
        s32 slot_word = slot;
        u8 *preview_state;
        u16 preview_flags;
        u32 adjustment_argument;
        u32 class_equipment;
        s16 stored_equipment;

        equipment_id = get_slot_equipment(selected_mode, army_offset, scenario_offset,
            army_base, equipment_selector_base, slot_word);

        /* Keep the stored halfword separate from the word passed through preview selection. */
        stored_equipment = (s16)equipment_id;
        preview_state = g_army_org_workspace;
        preview_flags = *(u16 *)(preview_state + PREVIEW_FLAGS_OFFSET);
        adjustment_argument = (u16)stored_equipment;
        if (preview_flags & PREVIEW_FLAG_INVENTORY) {
            if (stored_equipment == 0) {
                goto empty_preview_slot;
            }
            if (slot == *(u16 *)(preview_state + PREVIEW_EQUIPMENT_SLOT_OFFSET)) {
                s16 selection_index = *(s16 *)(preview_state + PREVIEW_SELECTION_INDEX_OFFSET);
                u16 inventory_index = ((u16 *)(preview_state + PREVIEW_INVENTORY_INDICES_OFFSET))[selection_index];

                adjustment_argument = g_equipment_inventory[inventory_index].equipment_id;
            }
        } else {
            if (preview_flags & PREVIEW_FLAG_CLASS_EQUIPMENT) {
                /* Preserve the full callback result until the final halfword conversion. */
                class_equipment = get_default_equipment(selected_mode, army_offset,
                    scenario_offset, army_base, equipment_selector_base, slot);
                adjustment_argument = class_equipment;
            }
        }

        slot++;
        if ((u16)adjustment_argument != 0) {
            total += (*adjustment_table)((u16)adjustment_argument);
        }
        goto check_next_slot;

    /* Keep this increment on the taken edge of the empty-slot branch. */
    empty_preview_slot:
        slot++;
    check_next_slot:
        ;
    } while (slot < 5);

    return (s16)total;
}
