/*
 * Attack selection and character growth share class defaults and equipment slots.
 *
 * ATTACK_TABLE holds the names, categories and elements of 0x10 byte AttackRecord rows.
 * attack_resolve_effective_category can also substitute an attack ID from ELEMENT_ATTACKS
 * at 0x8018B46C. Edit rows 0 through 3 there for attacks 0x2D through 0x30. Check the
 * separate element 7 branch first and the special handling of 0x91 in func_0022EF50.
 *
 * For progression, g_class_records supplies the base stats, growth bytes and two history
 * cutoffs. character_apply_level_up updates a CharacterRecord in place. Tune the level
 * ceiling at 99, the stat limits at 1000 exclusive and the random component in
 * roll_stat_growth_bonus. The equipment HP field feeds strength too.
 * character_init_stats_to_level replays these rules but replaces the resulting luck with
 * base luck.
 */

#include "game/character_record.h"
#include "game/class_field_lookups.h"
#include "game/equipment_data.h"

s32 class_get_row_attack_id(s32, s32, s32);
extern s32 rand(void);

#define CLASS_ROWS ((const CharacterClassRecord *)0x80187C14U)
#define ELEMENT_ATTACKS ((const u8 (*)[8])0x8018B46CU)

/* === Attack records and element selection === */

/* Return the stored name pointer for the low byte of attack_id. */
char *attack_get_name(s32 attack_id)
{
    return ATTACK_TABLE[(u8)attack_id].name;
}

/* Return the raw category at +0x04 for the attack byte, before any substitution. */
s32 attack_get_category(s32 attack_id)
{
    return ATTACK_TABLE[(u8)attack_id].category;
}

/*
 * Return the element at +0x05 for the attack byte. Only 0xFF and 0x0F defer to equipment.
 * Search the four supplied IDs in slot order and return the matching item's element, or
 * zero if the required equipment is missing.
 */
u8 attack_get_effective_element(s32 attack_id, s32 slot0, s32 slot1, s32 slot2, u16 slot3)
{
    AttackRecord *attack;
    u16 equipment_id;
    u8 element;

    attack = &ATTACK_TABLE[(u8)attack_id];
    element = attack->element;
    if ((element != 0xFF) & (element != 0x0F)) {
        return element;
    }

    /*
     * Category 3 checks only spellbooks. Other categories check only weapons. This query
     * never fills empty slots from class defaults.
     */
    if (attack->category == 3) {
        equipment_id = equipment_find_spellbook((u16)slot0, (u16)slot1,
                                                (u16)slot2, slot3);
    } else {
        equipment_id = equipment_find_weapon((u16)slot0, (u16)slot1,
                                             (u16)slot2, slot3);
    }

    if (equipment_id == 0) {
        return 0;
    }

    return equipment_get_element(equipment_id);
}

/* === Attack replacement and category selection === */

/*
 * Return the resolved category. If out_attack is present, write the low attack byte there
 * and replace it when a rule selects another ID. Use the two classes to fill empty slots
 * locally and element_id to adjust equipment ID 0xF3. The caller's slots stay intact.
 */
u8 attack_resolve_effective_category(u8 *out_attack, s32 primary_class, s32 secondary_class, s32 attack,
                                     u8 element_id, u16 slot0, u16 slot1, u16 slot2, u16 slot3)
{
    u8 attack_byte;
    s32 equipment_id;
    s32 equip3;
    s32 equip2;
    s32 equip1;
    s32 equip0;
    s32 attack_id;
    s32 matched_item;
    s32 attack_delta;
    s32 primary_id;
    s32 secondary_id;
    u32 category;
    u32 final_category;
    u8 equipment_element;
    u8 element;

    equipment_element = 0;
    secondary_id = secondary_class;
    primary_id = primary_class;
    element = element_id;
    if (out_attack != 0) {
        *out_attack = attack;
    }
    category = ATTACK_TABLE[(u8)attack].category;
    /* Categories 0, 1, 2 and 5 bypass every equipment and replacement rule. */
    if ((category >= 2U) && (((category == 2) | (category == 5)) == 0)) {
        /*
         * For each zero slot, prefer the primary class if its related ID equals the
         * secondary ID. Otherwise take the secondary default for that slot.
         */
        if (slot0 == 0) {
            s32 primary_offset;
            s32 alternate;
            s32 default_item;

            primary_offset = (primary_id & 0xFF) * sizeof(CharacterClassRecord);
            alternate = secondary_id & 0xFF;
            if (((CharacterClassRecord *)(primary_offset + 0x80187C14U))->related_class_id == alternate) {
                default_item = ((CharacterClassRecord *)(primary_offset + 0x80187C14U))->default_equipment_slot_0;
            } else {
                default_item = CLASS_ROWS[alternate].default_equipment_slot_0;
            }
            slot0 = default_item;
        }
        if (slot1 == 0) {
            s32 primary_offset;
            s32 alternate;
            s32 default_item;

            primary_offset = (primary_id & 0xFF) * sizeof(CharacterClassRecord);
            alternate = secondary_id & 0xFF;
            if (((CharacterClassRecord *)(primary_offset + 0x80187C14U))->related_class_id == alternate) {
                default_item = ((CharacterClassRecord *)(primary_offset + 0x80187C14U))->default_equipment_slot_1;
            } else {
                default_item = CLASS_ROWS[alternate].default_equipment_slot_1;
            }
            slot1 = default_item;
        }
        if (slot2 == 0) {
            s32 primary_offset;
            s32 alternate;
            s32 default_item;

            primary_offset = (primary_id & 0xFF) * sizeof(CharacterClassRecord);
            alternate = secondary_id & 0xFF;
            if (((CharacterClassRecord *)(primary_offset + 0x80187C14U))->related_class_id == alternate) {
                default_item = ((CharacterClassRecord *)(primary_offset + 0x80187C14U))->default_equipment_slot_2;
            } else {
                default_item = CLASS_ROWS[alternate].default_equipment_slot_2;
            }
            slot2 = default_item;
        }
        if (slot3 == 0) {
            s32 primary_offset;
            s32 alternate;
            s32 default_item;

            primary_offset = (primary_id & 0xFF) * sizeof(CharacterClassRecord);
            alternate = secondary_id & 0xFF;
            if (((CharacterClassRecord *)(primary_offset + 0x80187C14U))->related_class_id == alternate) {
                default_item = ((CharacterClassRecord *)(primary_offset + 0x80187C14U))->default_equipment_slot_3;
            } else {
                default_item = CLASS_ROWS[alternate].default_equipment_slot_3;
            }
            slot3 = default_item;
        }
        /*
         * Apply the 0xF3 + element_id rule to both supplied and default equipment. The
         * resulting item's own element drives the attack lookup.
         */
        if (slot0 == 0xF3) {
            slot0 += element;
        }
        if (slot1 == 0xF3) {
            slot1 += element;
        }
        if (slot2 == 0xF3) {
            slot2 += element;
        }
        if (slot3 == 0xF3) {
            slot3 += element;
        }
        equip0 = slot0 & 0xFFFF;
        equip1 = slot1 & 0xFFFF;
        equip2 = slot2 & 0xFFFF;
        equip3 = slot3 & 0xFFFF;
        /* Any spellbook takes precedence over every weapon, even one in an earlier slot. */
        matched_item = equipment_find_spellbook(equip0, equip1, equip2, equip3);
        if (!(matched_item & 0xFFFF)) {
            matched_item = equipment_find_weapon(equip0, equip1, equip2, equip3);
            attack_delta = attack - 0x2D;
        }
        if (matched_item & 0xFFFF) {
            equipment_element = equipment_get_element(matched_item & 0xFFFF);
            attack_delta = attack - 0x2D;
        }
        attack_byte = (u8)attack;
        /*
         * The byte difference covers 0x2D and 0x2E. IDs 0x2D through 0x30 require a match
         * with element 1 to 7. Otherwise use the front attack and return its raw category.
         */
        if ((((u8)attack_delta < 2U) | (attack_byte == 0x2F) || attack_byte == 0x30) &&
            (!(matched_item & 0xFFFF) || ((equipment_element == 0) | (equipment_element >= 8U)))) {
            attack = class_get_row_attack_id(primary_id & 0xFF, secondary_id & 0xFF, 0);
            if (out_attack != 0) {
                *out_attack = attack;
            }
            goto compute_category;
        }
        attack_id = attack & 0xFF;
        /*
         * Element 7 takes priority over the attack switch. It always returns category 3.
         * Only equipment 0xF9 through 0xFC changes the output ID, to 0x63 through 0x66 in
         * order.
         */
        if (equipment_element == 7) {
            equipment_id = matched_item & 0xFFFF;
            if (equipment_id == 0xF9) {
                if (out_attack != 0) {
                    *out_attack = 0x63;
                }
                return 3U;
            }
            if (equipment_id == 0xFA) {
                if (out_attack != 0) {
                    *out_attack = 0x64;
                }
                return 3U;
            }
            if (equipment_id == 0xFB) {
                if (out_attack != 0) {
                    *out_attack = 0x65;
                }
                return 3U;
            }
            if (equipment_id == 0xFC) {
                if (out_attack != 0) {
                    *out_attack = 0x66;
                }
                return 3U;
            }
            return 3U;
        } else {
            switch (attack_id) {
            /*
             * For these four attacks the table row is ID minus 0x2D. Only columns 1 to 6
             * reach this lookup.
             */
            case 0x2D:
                if (out_attack != 0) {
                    *out_attack = ELEMENT_ATTACKS[0][equipment_element];
                }
                return 3U;
            case 0x2F:
                if (out_attack != 0) {
                    *out_attack = ELEMENT_ATTACKS[2][equipment_element];
                }
                return 3U;
            case 0x2E:
                if (out_attack != 0) {
                    *out_attack = ELEMENT_ATTACKS[1][equipment_element];
                }
                return 3U;
            case 0x30:
                if (out_attack != 0) {
                    *out_attack = ELEMENT_ATTACKS[3][equipment_element];
                }
                return 3U;
            /* IDs 0x33 through 0x36 use fixed replacements 0x37, 0x57, 0x59 and 0x5F. */
            case 0x33:
                if (out_attack != 0) {
                    *out_attack = 0x37;
                }
                return 3U;
            case 0x34:
                if (out_attack != 0) {
                    *out_attack = 0x57;
                }
                return 3U;
            case 0x35:
                if (out_attack != 0) {
                    *out_attack = 0x59;
                }
                return 3U;
            case 0x36:
                if (out_attack != 0) {
                    *out_attack = 0x5F;
                }
                return 3U;
            case 0x91:
                if (out_attack != 0) {
                    /*
                     * Row 4 allows column zero. Elements of 8 or more would index beyond
                     * this eight byte row.
                     */
                    *out_attack = ELEMENT_ATTACKS[4][equipment_element];
                }
                return 4U;
            default:
                goto compute_category;
            }
        }
    } else {
        return category;
    }

compute_category:
    /* Read the category of the original or fallback ID without resolving it again. */
    final_category = attack & 0xFF;
    final_category = ATTACK_TABLE[final_category].category;
    return final_category;
}

/* === Historical classes and effective equipment === */

/* Resolve the historical class at the requested level. */
/*
 * Return the first history ID whose enabled cutoff exceeds the low byte of level. If
 * neither qualifies, return the class selected by the original pair.
 */
int class_resolve_history_at_level(u8 primary_class_id, u8 secondary_class_id, int level)
{
    int offset;
    u8 threshold;
    u8 selected_class;

    /*
     * Use the primary row on a related ID match, otherwise the secondary. History selects
     * once from that row without following the resulting class's own history.
     */
    selected_class = primary_class_id;
    if (((CharacterClassRecord *)0x80187C14)[selected_class & 0xFF].related_class_id != (secondary_class_id & 0xFF)) {
        selected_class = secondary_class_id;
    }

    /* Keep the byte offset: direct array indexing makes KMC retain a table
     * base register and changes the retail branch/addressing sequence. */
    offset = (selected_class & 0xFF) * sizeof(CharacterClassRecord);
    /*
     * The ID and cutoff pairs occupy +0x41 to +0x44. Compare the low level byte strictly
     * below each enabled cutoff. A cutoff of 0xFF disables that pair.
     */
    threshold = ((CharacterClassRecord *)(offset + 0x80187C14))->first_history_level_cutoff;
    if (threshold != 0xFF && (unsigned int)(level & 0xFF) < threshold) {
        selected_class = ((CharacterClassRecord *)(offset + 0x80187C14))->first_history_class_id;
    } else {
        offset = (selected_class & 0xFF) * sizeof(CharacterClassRecord);
        /* At equality the first interval has ended, so the second can still qualify. */
        threshold = ((CharacterClassRecord *)(offset + 0x80187C14))->second_history_level_cutoff;
        if (threshold != 0xFF && (unsigned int)(level & 0xFF) < threshold) {
            selected_class = ((CharacterClassRecord *)(offset + 0x80187C14))->second_history_class_id;
        }
    }

    return selected_class & 0xFF;
}

/* Return the selected slot's equipment, falling back to the class default. */
/*
 * Pass a slot byte from 0 to 3. Return the low 16 bits of the effective ID, possibly zero,
 * without changing the character.
 */
s32 character_get_slot_equipment(CharacterRecord *character, s32 equipment_slot)
{
    s32 slot;
    s32 equipment_id;
    u16 equipped_id;

    /* An out of range slot byte still reaches the callback array with that index. */
    slot = equipment_slot & 0xFF;
    equipment_id = 0;
    switch (slot) {
    case 0:
        equipment_id = character->equipment_slot_0;
        break;
    case 1:
        equipment_id = character->equipment_slot_1;
        break;
    case 2:
        equipment_id = character->equipment_slot_2;
        break;
    case 3:
        equipment_id = character->equipment_slot_3;
        break;
    }

    equipped_id = equipment_id & 0xFFFF;
    if (equipped_id == 0) {
        equipment_id = g_class_default_equipment_getters[equipment_slot & 0xFF](
            character->primary_class_id, character->secondary_class_id);
    }
    return equipment_id & 0xFFFF;
}

/* === One level of growth === */

/* Return the sum of two fresh rand() % 2 results for one stat, a bonus of 0 to 2. */
static inline s32 roll_two_parity_bonuses(void)
{
    s32 first_roll = rand();
    s32 second_roll = rand();

    return (first_roll % 2) + (second_roll % 2);
}

/* Return a fixed 1 for class ID 1 without drawing. Other IDs consume two rolls. */
static inline s32 roll_stat_growth_bonus(u8 class_id)
{
    return (class_id == 1) ? 1 : roll_two_parity_bonuses();
}

/* Return min(current + gain, exclusive_limit - 1) for the positive limits used here. */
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
/*
 * For each of seven stats, add the secondary class growth byte, one bonus and the sum of
 * equipment growth, then cap at 999. Luck gains come only from equipment and stop at 100.
 * Current HP, experience, fatigue and alignment stay unchanged.
 */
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

    /*
     * Use the secondary ID directly, bypassing the related class test. At level 99 or
     * higher there are no writes or rolls.
     */
    growth_class_id = character->secondary_class_id;
    current_level = character->level;
    if (current_level < 99U) {
        character->level = current_level + 1;
        growth_class_byte = growth_class_id;
        growth_class = &g_class_records[growth_class_byte];

        /* Soldiers get a fixed +1. Other classes roll twice for each of the seven gains. */
        /*
         * For a class other than 1, these 14 draws occur in stat order from max HP through
         * dexterity.
         */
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

            /*
             * The default lookup uses both class IDs. A slot contributes at most one
             * item's bonuses even when inventory reserves both copies.
             */
            if ((u16)equipped_item_id == 0) {
                equipped_item_id = g_class_default_equipment_getters[slot](
                    character->primary_class_id, character->secondary_class_id);
            }
            item_id = (u16)equipped_item_id;
            if (item_id == 0) {
                continue;
            }

            /*
             * Each packed bonus adds 0 to 3 per slot, up to 12 across four slots. The top
             * two bits of growth[0] increase both max HP and strength. Bits 4 and 5 of
             * that byte are skipped.
             */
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

/* === Starting stats and growth history === */

/* These inline lookups use the same class fields as the standalone accessors. */
/* Return the body code from the matching primary or fall back to the secondary. */
static inline u8 get_class_body_code(u8 primary_class_id, u8 secondary_class_id)
{
    if (g_class_records[primary_class_id].related_class_id == secondary_class_id) {
        return g_class_records[primary_class_id].body_code;
    }
    return g_class_records[secondary_class_id].body_code;
}

/* Return the selected class element, including the randomization marker 0xFF. */
static inline u8 get_class_element(u8 primary_class_id, u8 secondary_class_id)
{
    if (g_class_records[primary_class_id].related_class_id == secondary_class_id) {
        return g_class_records[primary_class_id].element;
    }
    return g_class_records[secondary_class_id].element;
}

/* Read base alignment from the original class pair for initialization. */
static inline u8 get_class_base_alignment(u8 primary_class_id, u8 secondary_class_id)
{
    if (g_class_records[primary_class_id].related_class_id == secondary_class_id) {
        return g_class_records[primary_class_id].base_alignment;
    }
    return g_class_records[secondary_class_id].base_alignment;
}

/* Read base luck from the original pair for the final write after growth. */
static inline u8 get_class_base_luck(u8 primary_class_id, u8 secondary_class_id)
{
    if (g_class_records[primary_class_id].related_class_id == secondary_class_id) {
        return g_class_records[primary_class_id].base_luck;
    }
    return g_class_records[secondary_class_id].base_luck;
}

/*
 * Choose a class for the step beginning at level. As in class_resolve_history_at_level,
 * the first enabled cutoff above level wins. Otherwise keep the selected row.
 */
static inline u8 get_growth_class(u8 primary_class_id, u8 secondary_class_id, u8 level)
{
    u8 class_id;

    if (g_class_records[primary_class_id].related_class_id != secondary_class_id) {
        class_id = secondary_class_id;
    } else {
        class_id = primary_class_id;
    }

    /* For example, a first cutoff of 5 still applies to the step from 4 to 5. */
    if (g_class_records[class_id].first_history_level_cutoff != 0xFF &&
        level < g_class_records[class_id].first_history_level_cutoff) {
        class_id = g_class_records[class_id].first_history_class_id;
    } else if (g_class_records[class_id].second_history_level_cutoff != 0xFF &&
               level < g_class_records[class_id].second_history_level_cutoff) {
        class_id = g_class_records[class_id].second_history_class_id;
    }

    return class_id;
}

/* Initialize character stats at level one and replay class growth to the requested level. */
/*
 * Set the character's level to min(99, max(1, (u8)target_level)), fill HP and restore the
 * input class IDs. The starting class supplies the base stats. The original pair supplies
 * element, alignment and final luck.
 */
void character_init_stats_to_level(CharacterRecord *character, int target_level)
{
    u8 primary_class_id;
    u8 secondary_class_id;
    u8 starting_class_id;
    u8 body_code;
    u8 class_element;
    int level;
    CharacterClassRecord *starting_class;

    primary_class_id = character->primary_class_id;
    secondary_class_id = character->secondary_class_id;

    starting_class_id = get_growth_class(primary_class_id, secondary_class_id, 1);

    /*
     * Use the level 1 history row for gender. Code 3 maps to 0, code 4 draws a random bit
     * and other codes pass through.
     */
    body_code = get_class_body_code(starting_class_id, starting_class_id);
    if (body_code == 3) {
        character->gender = 0;
    } else if (body_code == 4) {
        character->gender = rand() & 1;
    } else {
        character->gender = body_code;
    }

    /* Seed the level-one stats from the starting class in the character's history. */
    starting_class = &g_class_records[starting_class_id];
    character->max_hp = starting_class->base_max_hp;
    character->strength = starting_class->base_strength;
    character->vitality = starting_class->base_vitality;
    character->intelligence = starting_class->base_intelligence;
    character->mentality = starting_class->base_mentality;
    character->agility = starting_class->base_agility;
    character->dexterity = starting_class->base_dexterity;

    /* The element marker 0xFF draws a value from 1 to 4. */
    class_element = get_class_element(primary_class_id, secondary_class_id);
    if (class_element == 0xFF) {
        character->element = (rand() % 4) + 1;
    } else {
        character->element = class_element;
    }

    character->alignment = get_class_base_alignment(primary_class_id, secondary_class_id);
    character->level = 1;

    /* Replay each level-up under the historical growth class, then restore the original class IDs. */
    /*
     * A target byte of 0 or 1 skips growth. Values above 99 keep iterating, but further
     * calls stop changing the character at 99.
     */
    for (level = 1; level < (u8)target_level; level++) {
        u8 growth_class_id = get_growth_class(primary_class_id, secondary_class_id, level);

        /*
         * Setting both IDs makes this step use the historical growth row and its defaults.
         * Nonzero stored equipment carries through every step.
         */
        character->secondary_class_id = growth_class_id;
        character->primary_class_id = growth_class_id;
        character_apply_level_up(character);
    }

    /*
     * Refill HP only after replay. The last assignment discards every equipment luck gain
     * from the simulated levels.
     */
    character->hp = character->max_hp;
    character->primary_class_id = primary_class_id;
    character->secondary_class_id = secondary_class_id;
    character->luck = get_class_base_luck(primary_class_id, secondary_class_id);
}
