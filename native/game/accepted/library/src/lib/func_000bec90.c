#include "game/character_record.h"
#include "game/character_equipment.h"

/* Check a character's stored and class-default equipment slots for a requested item. */
s32 func_000bec90(s32 character_index_word, s32 target_equipment_word)
{
    s32 slot;
    EquipmentSelector *check;
    s32 character_index;
    s32 target_equipment;
    s32 switch_value;
    s32 result_value;
    u8 result;
    u16 equipment_id;
    CharacterRecord *slot_character;
    CharacterRecord *character;

    result = 0;
    target_equipment_word &= 0xFFFF;
    if (target_equipment_word != 0) {
        slot = 0;
        character_index = character_index_word & 0xFF;
        character = &g_player_character_records[character_index].record;
        slot_character = character;
        target_equipment = target_equipment_word;
        check = g_army_org_default_equipment_getters;
loop:
        switch_value = (slot + 1) & 0xFF;
        switch (switch_value) {
        case 1:
            equipment_id = slot_character->equipment_slot_0;
            break;
        case 2:
            equipment_id = slot_character->equipment_slot_1;
            break;
        case 3:
            equipment_id = slot_character->equipment_slot_2;
            break;
        default:
            equipment_id = slot_character->equipment_slot_3;
            break;
        }
        if (target_equipment == equipment_id) {
            result++;
        }
        result_value = result & 0xFF;
        if (result_value == 0) {
            if (target_equipment == ((*check)(character->primary_class_id,
                                      character->secondary_class_id) & 0xFFFF)) {
                result++;
            }
            result_value = result & 0xFF;
            slot += 1;
            if (result_value == 0) {
                check += 1;
                if (slot >= 4) {
                    goto done;
                }
                goto loop;
            }
        }
    } else {
done:
        result_value = result & 0xFF;
    }
    return result_value;
}
