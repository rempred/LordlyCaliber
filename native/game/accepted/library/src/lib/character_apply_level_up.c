#include "game/character_record.h"
#include "game/class_field_lookups.h"

extern s32 rand(void);
extern u32 equipment_get_hp_growth_bonus(s32);
extern s32 equipment_get_intelligence_growth_bonus(s32);
extern s32 equipment_get_agility_growth_bonus(s32);
extern u32 equipment_get_dexterity_growth_bonus(s32);
extern s32 equipment_get_vitality_growth_bonus(s32);
extern s32 equipment_get_mentality_growth_bonus(s32);
extern s32 equipment_get_luck_growth_bonus(s32);

static inline s32 roll_two_parity_bonuses(void)
{
    s32 first_roll = rand();
    s32 second_roll = rand();

    return (first_roll % 2) + (second_roll % 2);
}

static inline s32 roll_stat_growth_bonus(u8 class_id)
{
    return (class_id == 1) ? 1 : roll_two_parity_bonuses();
}

static inline u16 add_stat_capped(u16 current, u16 gain, s32 exclusive_limit)
{
    u16 result;

    if (current + gain < exclusive_limit) {
        result = current + gain;
    } else {
        result = exclusive_limit - 1;
    }
    return result;
}

/* Apply one level of class and equipment growth to a character below level 99. */
void character_apply_level_up(CharacterRecord *character)
{
    s16 luck_delta;
    s32 growth_class_id;
    s32 current_level;
    u8 growth_class_byte;
    CharacterClassRecord *growth_class;
    s32 growth_roll;
    u16 max_hp_gain;
    u16 strength_gain;
    u16 vitality_gain;
    u16 intelligence_gain;
    u16 mentality_gain;
    u16 agility_gain;
    u16 dexterity_gain;
    u16 new_luck;
    s32 slot_index;

    growth_class_id = character->secondary_class_id;
    current_level = character->level;
    if (current_level < 99U) {
        character->level = current_level + 1;
        growth_class_byte = growth_class_id;
        growth_class = &g_class_records[growth_class_byte];

        /* Soldiers get a fixed +1. Other classes roll twice for each of the seven gains. */
        growth_roll = roll_stat_growth_bonus(growth_class_byte);
        max_hp_gain = growth_class->max_hp_growth + growth_roll;

        growth_roll = roll_stat_growth_bonus(growth_class_byte);
        strength_gain = growth_class->strength_growth + growth_roll;

        growth_roll = roll_stat_growth_bonus(growth_class_byte);
        vitality_gain = growth_class->vitality_growth + growth_roll;

        growth_roll = roll_stat_growth_bonus(growth_class_byte);
        intelligence_gain = growth_class->intelligence_growth + growth_roll;

        growth_roll = roll_stat_growth_bonus(growth_class_byte);
        mentality_gain = growth_class->mentality_growth + growth_roll;

        growth_roll = roll_stat_growth_bonus(growth_class_byte);
        agility_gain = growth_class->agility_growth + growth_roll;

        growth_roll = roll_stat_growth_bonus(growth_class_byte);
        dexterity_gain = growth_class->dexterity_growth + growth_roll;

        luck_delta = 0;

        /* An empty equipment slot uses its class default when one is available. */
        for (slot_index = 0; slot_index < 4; slot_index++) {
            u8 slot = slot_index;
            s32 equipped_item_id = 0;
            s32 item_id;

            switch (slot) {
            case 0:
                equipped_item_id = character->equipment_slot_0;
                break;
            case 1:
                equipped_item_id = character->equipment_slot_1;
                break;
            case 2:
                equipped_item_id = character->equipment_slot_2;
                break;
            case 3:
                equipped_item_id = character->equipment_slot_3;
                break;
            }

            if ((u16)equipped_item_id == 0) {
                equipped_item_id = g_class_default_equipment_getters[slot](
                    character->primary_class_id, character->secondary_class_id);
            }
            item_id = (u16)equipped_item_id;
            if (item_id == 0) {
                continue;
            }

            max_hp_gain += (s8)equipment_get_hp_growth_bonus(item_id);
            strength_gain += (s8)equipment_get_hp_growth_bonus(item_id);
            intelligence_gain += (s8)equipment_get_intelligence_growth_bonus(item_id);
            agility_gain += (s8)equipment_get_agility_growth_bonus(item_id);
            dexterity_gain += (s8)equipment_get_dexterity_growth_bonus(item_id);
            vitality_gain += (s8)equipment_get_vitality_growth_bonus(item_id);
            mentality_gain += (s8)equipment_get_mentality_growth_bonus(item_id);
            luck_delta += (s8)equipment_get_luck_growth_bonus(item_id);
        }

        /* Apply the gains after equipment bonuses, capping each stat at 999. */
        character->max_hp = add_stat_capped(character->max_hp, max_hp_gain, 1000);
        character->strength = add_stat_capped(character->strength, strength_gain, 1000);
        character->vitality = add_stat_capped(character->vitality, vitality_gain, 1000);
        character->intelligence = add_stat_capped(character->intelligence, intelligence_gain, 1000);
        character->mentality = add_stat_capped(character->mentality, mentality_gain, 1000);
        character->agility = add_stat_capped(character->agility, agility_gain, 1000);
        character->dexterity = add_stat_capped(character->dexterity, dexterity_gain, 1000);

        /* Only equipment contributes to the luck gain. Clamp the result to 0 through 100. */
        if (character->luck + luck_delta < 0) {
            character->luck = 0;
            return;
        }
        if (character->luck + luck_delta < 101) {
            new_luck = character->luck + luck_delta;
        } else {
            new_luck = 100;
        }
        character->luck = new_luck;
    }
}
