/*
 * Item use rules and equipment bonuses for army organization, battle and level gains.
 *
 * ItemRecord rows at ITEM_TABLE (0x8018E6CC) span 0x0C bytes. EquipmentRecord rows at
 * EQUIPMENT_TABLE (0x8018C40C) span 0x20. These queries use the low 16 bits of each ID as
 * a row index without checking the table length. The two kinds of ID address separate
 * tables.
 *
 * To change item targeting, see item_get_target_mode at item offset +0x08 and the use bit
 * at +0x09. For equipment ID 132, tune the divisor 20 in all six stat getters. For level
 * gains edit the packed pairs at +0x18 and +0x19. equipment_get_hp_growth_bonus affects
 * both max HP and strength. Edit has_weapon_type for weapon categories and
 * equipment_find_spellbook for category 23.
 */

#include "game/character_record.h"
#include "game/equipment_data.h"

#define PLAYER_CHARACTER_RECORDS ((CharacterRecord56 *)0x80193BC0U)

/* g_player_character_records[1].record.strength */
u16 D_80193C14;
/* g_player_character_records[1].record.vitality */
u16 D_80193C16;
/* g_player_character_records[1].record.intelligence */
u16 D_80193C18;
/* g_player_character_records[1].record.mentality */
u16 D_80193C1A;
/* g_player_character_records[1].record.agility */
u16 D_80193C1C;
/* g_player_character_records[1].record.dexterity */
u16 D_80193C1E;
/* This established symbol avoids the extra frame produced for a numeric base. */
extern unsigned char D_8018C410[][32];

/* === Item menu and targeting rules === */

/* Return the name pointer at the start of the item row for item_id. */
s8 *item_get_name(s32 item_id)
{
    return ITEM_TABLE[(u16)item_id].name;
}

/*
 * Return the category byte at +0x04. Inventory filter 6 excludes categories 3 and 4, while
 * higher item filters select just those two.
 */
unsigned char item_get_category(int item_id)
{
    return ITEM_TABLE[(u16)item_id].field_04[0];
}

/*
 * Return the exclusion byte at +0x05. The squad pack list requires zero here plus a
 * nonzero ID and stock count.
 */
unsigned char item_get_squad_pack_exclusion(int item_id)
{
    return ITEM_TABLE[(u16)item_id].field_04[1];
}

/*
 * Return the target mode at +0x08. The army menu handles 1 as a single target and takes
 * its group path otherwise.
 */
unsigned char item_get_target_mode(int item_id)
{
    /* The scenario preview tests bit 0, but group application tests equality with 2. */
    return ITEM_TABLE[(u16)item_id].field_08[0];
}

/*
 * Return all use flags at +0x09. The army menu requires bit 0x01 and checks for free stock
 * separately.
 */
unsigned char item_get_use_flags(int item_id)
{
    return ITEM_TABLE[(u16)item_id].field_08[1];
}

/* === Equipment properties and effect masks === */

/* Return the complete inflict mask at +0x1B before any target protection checks. */
int equipment_get_inflict_flags(int equipment_id)
{
    return EQUIPMENT_TABLE[(u16)equipment_id].inflict;
}

/* Return the protection mask at +0x1C, which battle code combines across gear. */
unsigned char equipment_get_protect_flags(int equipment_id)
{
    return EQUIPMENT_TABLE[(u16)equipment_id].protect;
}

/* Return the name pointer at the start of the equipment row for equipment_id. */
s8 *equipment_get_name(s32 equipment_id)
{
    return EQUIPMENT_TABLE[(u16)equipment_id].name;
}

/* Return the category at +0x04 for matching equipment overrides and weapons. */
u8 equipment_get_category(s32 equipment_id)
{
    return EQUIPMENT_TABLE[(u16)equipment_id].category;
}

/* Return the equipment element at +0x05, resolving 0x10 through player row 1. */
s32 equipment_get_element(s32 equipment_id)
{
    u8 element;

    element = EQUIPMENT_TABLE[(u16)equipment_id].element;
    if (element == 0x10) {
        /* Player record 1 supplies this byte regardless of who holds the item. */
        element = PLAYER_CHARACTER_RECORDS[1].record.element;
    }
    return element;
}

/*
 * Return the rank at +0x06. Deleting a player removes a copy of each rank zero class
 * default from total stock.
 */
unsigned char equipment_get_rank(int equipment_id)
{
    return EQUIPMENT_TABLE[(u16)equipment_id].rank;
}

/* Return the unsigned price halfword at +0x08 before any quantity calculation. */
u16 equipment_get_price(s32 equipment_id)
{
    return EQUIPMENT_TABLE[(u16)equipment_id].price;
}

/* === Signed stat bonuses === */

/* Return the signed luck byte at +0x10. Equipment 132 uses this field too. */
s8 equipment_get_luck_bonus(s32 equipment_id)
{
    return EQUIPMENT_TABLE[(u16)equipment_id].luck;
}

/* Return signed strength from +0x0A, or player row 1 strength / 20 for ID 132. */
s8 equipment_get_strength_bonus(u16 equipment_id)
{
    u8 bonus;

    /*
     * For ID 132 (0x84), divide the unsigned stat first. A stat of 999 gives 49. Each of
     * the six getters narrows the result to a byte and returns it as s8.
     */
    if (equipment_id == 132) {
        bonus = D_80193C14 / 20;
    } else {
        bonus = g_equipment_table[equipment_id].strength;
    }
    /* The same signed return applies to stored bytes, so 0xFF contributes -1. */
    return bonus;
}

/* Return signed vitality from +0x0E, or player row 1 vitality / 20 for ID 132. */
s8 equipment_get_vitality_bonus(u16 equipment_id)
{
    u8 bonus;

    if (equipment_id == 132) {
        bonus = D_80193C16 / 20;
    } else {
        bonus = g_equipment_table[equipment_id].vitality;
    }
    return bonus;
}

/* Return signed intelligence from +0x0B, or row 1 intelligence / 20 for ID 132. */
s8 equipment_get_intelligence_bonus(u16 equipment_id)
{
    u8 bonus;

    if (equipment_id == 132) {
        bonus = D_80193C18 / 20;
    } else {
        bonus = g_equipment_table[equipment_id].intelligence;
    }
    return bonus;
}

/* Return signed mentality from +0x0F, or row 1 mentality / 20 for ID 132. */
s8 equipment_get_mentality_bonus(u16 equipment_id)
{
    u8 bonus;

    if (equipment_id == 132) {
        bonus = D_80193C1A / 20;
    } else {
        bonus = g_equipment_table[equipment_id].mentality;
    }
    return bonus;
}

/* Return signed agility from +0x0C, or player row 1 agility / 20 for ID 132. */
s8 equipment_get_agility_bonus(u16 equipment_id)
{
    u8 bonus;

    if (equipment_id == 132) {
        bonus = D_80193C1C / 20;
    } else {
        bonus = g_equipment_table[equipment_id].agility;
    }
    return bonus;
}

/* Return signed dexterity from +0x0D, or row 1 dexterity / 20 for ID 132. */
s8 equipment_get_dexterity_bonus(u16 equipment_id)
{
    u8 bonus;

    if (equipment_id == 132) {
        bonus = D_80193C1E / 20;
    } else {
        bonus = g_equipment_table[equipment_id].dexterity;
    }
    return bonus;
}

/* === Signed resistance bonuses === */

/*
 * Return physical resistance at +0x11 for element 0. These seven signed adjustments can
 * reduce the corresponding class resistance.
 */
s8 equipment_get_physical_resistance_bonus(s32 equipment_id)
{
    return EQUIPMENT_TABLE[(u16)equipment_id].physical_resist;
}

/* Return the signed air adjustment at +0x12 for elements 1, 9 and 13. */
s8 equipment_get_air_resistance_bonus(s32 equipment_id)
{
    return EQUIPMENT_TABLE[(u16)equipment_id].air_resist;
}

/* Return the signed fire adjustment at +0x13 for elements 2, 10 and 14. */
s8 equipment_get_fire_resistance_bonus(s32 equipment_id)
{
    return EQUIPMENT_TABLE[(u16)equipment_id].fire_resist;
}

/* Return the signed earth adjustment at +0x14 for elements 3 and 11. */
s8 equipment_get_earth_resistance_bonus(s32 equipment_id)
{
    return EQUIPMENT_TABLE[(u16)equipment_id].earth_resist;
}

/* Return the signed water adjustment at +0x15 for elements 4 and 12. */
s8 equipment_get_water_resistance_bonus(s32 equipment_id)
{
    return EQUIPMENT_TABLE[(u16)equipment_id].water_resist;
}

/* Return the signed virtue adjustment at +0x16 for element 5. */
s8 equipment_get_virtue_resistance_bonus(s32 equipment_id)
{
    return EQUIPMENT_TABLE[(u16)equipment_id].virtue_resist;
}

/* Return the signed bane adjustment at +0x17 for element 6. */
s8 equipment_get_bane_resistance_bonus(s32 equipment_id)
{
    return EQUIPMENT_TABLE[(u16)equipment_id].bane_resist;
}

/* === Packed growth bonuses === */

/*
 * Return bits 7 and 6 of +0x18 as a gain of 0 to 3. character_apply_level_up adds this
 * value once to max HP and once to strength per effective slot.
 */
u32 equipment_get_hp_growth_bonus(s32 equipment_id)
{
    /* For example, 0xB4 yields 2 for both stats, 1 for intelligence and 0 for agility. */
    return EQUIPMENT_TABLE[(u16)equipment_id].growth[0] >> 6;
}

/*
 * Return bits 5 and 4 of +0x18 as 0 to 3. Their stat is unresolved. The level routine
 * skips this pair.
 */
int func_00045800(int equipment_id)
{
    return (EQUIPMENT_TABLE[(u16)equipment_id].growth[0] >> 4) & 3;
}

/* Return intelligence growth from mask 0x0C at +0x18, scaled to 0 through 3. */
s32 equipment_get_intelligence_growth_bonus(s32 equipment_id)
{
    return (EQUIPMENT_TABLE[(u16)equipment_id].growth[0] >> 2) & 3;
}

/* Return agility growth from the low two bits of +0x18. */
s32 equipment_get_agility_growth_bonus(s32 equipment_id)
{
    return EQUIPMENT_TABLE[(u16)equipment_id].growth[0] & 3;
}

/* Return dexterity growth from the high two bits of +0x19. */
u32 equipment_get_dexterity_growth_bonus(s32 equipment_id)
{
    return EQUIPMENT_TABLE[(u16)equipment_id].growth[1] >> 6;
}

/* Return vitality growth from mask 0x30 at +0x19, scaled to 0 through 3. */
s32 equipment_get_vitality_growth_bonus(s32 equipment_id)
{
    return (EQUIPMENT_TABLE[(u16)equipment_id].growth[1] >> 4) & 3;
}

/* Return mentality growth from mask 0x0C at +0x19, scaled to 0 through 3. */
s32 equipment_get_mentality_growth_bonus(s32 equipment_id)
{
    return (EQUIPMENT_TABLE[(u16)equipment_id].growth[1] >> 2) & 3;
}

/*
 * Return luck growth from the low two bits of +0x19. Four slots can add up to 12 before
 * the level routine caps luck at 100.
 */
s32 equipment_get_luck_growth_bonus(s32 equipment_id)
{
    return EQUIPMENT_TABLE[(u16)equipment_id].growth[1] & 3;
}

/* === Class change purchases and equipment searches === */

/*
 * Return 1 if flag 0x80 at +0x1A is set, else 0. When a required default has a stock row
 * but no free copy, this bit blocks buying it during a class change.
 */
unsigned int equipment_get_class_change_purchase_block_flag(int equipment_id)
{
    return EQUIPMENT_TABLE[(u16)equipment_id].flags >> 7;
}

/*
 * Test the category of the supplied ID. Return 1 for categories 1 through 13 or 24 and 0
 * otherwise.
 */
static inline int has_weapon_type(int equipment_id)
{
    int type = EQUIPMENT_TABLE[(u16)equipment_id].category;

    /* Separate returns retain KMC's branch chain; a combined boolean is shorter. */
    /* The category starts as a u8, so excluding zero makes type < 14 select 1 to 13. */
    if (type != 0) {
        if (type < 14) {
            return 1;
        }
        if (type == 24) {
            return 1;
        }
    }
    return 0;
}

/* Return whether the equipment ID has a weapon category, without testing stock. */
int equipment_is_weapon(int equipment_id)
{
    return has_weapon_type(equipment_id);
}

/*
 * Search item0 through item3 in order. Return the first weapon ID as a halfword or zero on
 * a miss. Both search functions inspect row zero for a zero slot.
 */
int equipment_find_weapon(int item0, int item1, int item2, int item3)
{
    if (has_weapon_type(item0)) {
        return item0 & 0xFFFF;
    }
    if (has_weapon_type(item1)) {
        return item1 & 0xFFFF;
    }
    if (has_weapon_type(item2)) {
        return item2 & 0xFFFF;
    }
    if (has_weapon_type(item3)) {
        return item3 & 0xFFFF;
    }
    return 0;
}

/* Return the first category 23 equipment ID in slot order, or zero if none matches. */
int equipment_find_spellbook(unsigned short item0, unsigned short item1,
                  unsigned short item2, unsigned short item3)
{
    /*
     * D_8018C410 starts at +0x04 of equipment row zero. The 32 byte stride keeps each [0]
     * on a category byte.
     */
    if (D_8018C410[item0][0] == 23) {
        return item0;
    }

    if (D_8018C410[item1][0] == 23) {
        return item1;
    }

    if (D_8018C410[item2][0] == 23) {
        return item2;
    }

    return D_8018C410[item3][0] == 23 ? item3 : 0;
}
