#include "game/army_org.h"
#include "game/character_equipment_preview.h"

static inline u32 stored_slot_equipment(const CharacterRecord *character, u16 slot)
{
    switch ((u8)slot) {
    case 1: return character->equipment_slot_0;
    case 2: return character->equipment_slot_1;
    case 3: return character->equipment_slot_2;
    default: return character->equipment_slot_3;
    }
}

static inline u32 slot_equipment_or_default(u32 slot, u32 character_offset, u32 base, u32 selector_base)
{
    u32 callback_slot, primary, secondary, item;
    const CharacterRecord *character;
    u16 slot_word = slot;
    character = (const CharacterRecord *)(character_offset + base);
    primary = character->primary_class_id;
    secondary = character->secondary_class_id;
    item = stored_slot_equipment(character, (u8)slot_word);
    callback_slot = (u8)slot_word;
    if ((u16)item == 0 && ((callback_slot != 0) & (callback_slot < 5))) {
        item = (*(EquipmentSelector *)(selector_base + callback_slot * sizeof(EquipmentSelector)))(primary, secondary);
    }
    return (u16)item;
}

u16 func_000bb694(u8 remove, u16 equipment)
{
    s32 member;
    s32 slot;
    s32 count;
    CharacterRecord56 *players = g_player_character_records;
    u32 selector_base = (u32)g_army_org_default_equipment_getters - sizeof(EquipmentSelector);

    count = 0;
    for (member = 1; member < PLAYER_CHARACTER_TABLE_COUNT; member++) {
        CharacterRecord *record = &players[member].record;
        u8 primary = record->primary_class_id;
        u8 secondary = record->secondary_class_id;

        if (secondary && !(ARMY_ORG_WORKSPACE->members[member].flags & ARMY_ORG_FLAG_LOCKED)) {
            for (slot = 1; slot < 5; slot++) {
                u16 selected = slot_equipment_or_default(slot, (u8)member * sizeof(CharacterRecord56),
                        (u32)players, selector_base);

                if (selected == equipment &&
                        (u16)(*(EquipmentSelector *)(selector_base + slot * sizeof(EquipmentSelector)))(primary, secondary) != selected) {
                    count++;
                    if (remove) {
                        g_equipment_inventory[(u16)inventory_find_equipment_index(selected)].equipped_count--;
                        switch ((u16)slot) {
                        case 1: record->equipment_slot_0 = 0; break;
                        case 2: record->equipment_slot_1 = 0; break;
                        case 3: record->equipment_slot_2 = 0; break;
                        case 4: record->equipment_slot_3 = 0; break;
                        }
                    }
                }
            }
        }
    }
    return count;
}

