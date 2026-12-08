#include "game/character_record.h"
#include "game/class_field_lookups.h"
#include "game/record_name_selection.h"
#include "game/class_entry.h"

/* Points to &g_class_records[0].movement_type (+0x2C view used by the retail compiler). */
extern ClassEntry D_80187C40[];
extern u8 *lib_strcpy(u8 *destination, const u8 *source);
extern u8 equipment_get_category(s32 equipment_id);
extern u8 class_get_body_code(s32 primary_class_id, s32 secondary_class_id);
extern int rand(void);

/* Build a 0x34-byte character from class defaults and optional overrides. */
void character_build_from_class(CharacterRecord *character, u32 class_id, s32 target_level,
                                u32 first_equipment_override, u32 second_equipment_override)
{
    u32 secondary_class_id = D_80187C40[class_id].related_class_19;
    u8 equipment_category;
    u32 body_code;

    if (secondary_class_id == 0) {
        secondary_class_id = class_id;
    }
    lib_strcpy(character->name, class_get_name((u8)class_id, (u8)secondary_class_id));
    character->primary_class_id = class_id;
    character->secondary_class_id = secondary_class_id;
    character->level = target_level;
    character->equipment_slot_0 = class_get_default_equipment_slot_0((u8)class_id, (u8)secondary_class_id);
    character->equipment_slot_1 = class_get_default_equipment_slot_1((u8)class_id, (u8)secondary_class_id);
    character->equipment_slot_2 = class_get_default_equipment_slot_2((u8)class_id, (u8)secondary_class_id);
    character->equipment_slot_3 = class_get_default_equipment_slot_3((u8)class_id, (u8)secondary_class_id);

    if (first_equipment_override != 0) {
        equipment_category = equipment_get_category((u16)first_equipment_override);
        if (equipment_get_category(character->equipment_slot_0) == equipment_category) {
            character->equipment_slot_0 = first_equipment_override;
        }
        if (equipment_get_category(character->equipment_slot_1) == equipment_category) {
            character->equipment_slot_1 = first_equipment_override;
        }
        if (equipment_get_category(character->equipment_slot_2) == equipment_category) {
            character->equipment_slot_2 = first_equipment_override;
        }
        if (equipment_get_category(character->equipment_slot_3) == equipment_category) {
            character->equipment_slot_3 = first_equipment_override;
        }
    }
    if (second_equipment_override != 0) {
        equipment_category = equipment_get_category((u16)second_equipment_override);
        if (equipment_get_category(character->equipment_slot_0) == equipment_category) {
            character->equipment_slot_0 = second_equipment_override;
        }
        if (equipment_get_category(character->equipment_slot_1) == equipment_category) {
            character->equipment_slot_1 = second_equipment_override;
        }
        if (equipment_get_category(character->equipment_slot_2) == equipment_category) {
            character->equipment_slot_2 = second_equipment_override;
        }
        if (equipment_get_category(character->equipment_slot_3) == equipment_category) {
            character->equipment_slot_3 = second_equipment_override;
        }
    }
    character_init_stats_to_level(character, (u8)target_level);
    character_assign_name(1, character - g_scenario_character_records);
    body_code = class_get_body_code((u8)class_id, (u8)secondary_class_id);
    if (body_code == 3) {
        character->gender = 0;
    } else if (body_code == 4) {
        character->gender = rand() & 1;
    } else {
        character->gender = body_code;
    }
}
