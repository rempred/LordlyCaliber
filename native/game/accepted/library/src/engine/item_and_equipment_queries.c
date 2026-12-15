/*
 * Item use rules and equipment bonuses for army organization, battle and level gains.
 *
 * ItemRecord rows at D_8018E6CC span 0x0C bytes. EquipmentRecord rows at
 * g_equipment_table span 0x20. These queries use the low 16 bits of each ID as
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
#include "game/resident_names.h"

extern const ItemRecord D_8018E6CC[];

/* === Item menu and targeting rules === */

/* Return the name pointer at the start of the item row for item_id. */
s8 *item_get_name(s32 item_id)
{
    return D_8018E6CC[(u16)item_id].name;
}

/*
 * Return the category byte at +0x04. Inventory filter 6 excludes categories 3 and 4, while
 * higher item filters select just those two.
 */
unsigned char item_get_category(int item_id)
{
    return D_8018E6CC[(u16)item_id].field_04[0];
}

/*
 * Return the exclusion byte at +0x05. The squad pack list requires zero here plus a
 * nonzero ID and stock count.
 */
unsigned char item_get_squad_pack_exclusion(int item_id)
{
    return D_8018E6CC[(u16)item_id].field_04[1];
}

/*
 * Return the target mode at +0x08. The army menu handles 1 as a single target and takes
 * its group path otherwise.
 */
unsigned char item_get_target_mode(int item_id)
{
    /* The scenario preview tests bit 0, but group application tests equality with 2. */
    return D_8018E6CC[(u16)item_id].field_08[0];
}

/*
 * Return all use flags at +0x09. The army menu requires bit 0x01 and checks for free stock
 * separately.
 */
unsigned char item_get_use_flags(int item_id)
{
    return D_8018E6CC[(u16)item_id].field_08[1];
}

/* === Equipment properties and effect masks === */

/* Return the complete inflict mask at +0x1B before any target protection checks. */
int equipment_get_inflict_flags(int equipment_id)
{
    return g_equipment_table[(u16)equipment_id].inflict;
}

/* Return the protection mask at +0x1C, which battle code combines across gear. */
unsigned char equipment_get_protect_flags(int equipment_id)
{
    return g_equipment_table[(u16)equipment_id].protect;
}

/* Return the name pointer at the start of the equipment row for equipment_id. */
s8 *equipment_get_name(s32 equipment_id)
{
    return g_equipment_table[(u16)equipment_id].name;
}

/* Return the category at +0x04 for matching equipment overrides and weapons. */
u8 equipment_get_category(s32 equipment_id)
{
    return g_equipment_table[(u16)equipment_id].category;
}

/* Return the equipment element at +0x05, resolving 0x10 through player row 1. */
s32 equipment_get_element(s32 equipment_id)
{
    u8 element;

    element = g_equipment_table[(u16)equipment_id].element;
    if (element == 0x10) {
        /* Player record 1 supplies this byte regardless of who holds the item. */
        element = g_player_character_records[1].record.element;
    }
    return element;
}

/*
 * Return the rank at +0x06. Deleting a player removes a copy of each rank zero class
 * default from total stock.
 */
unsigned char equipment_get_rank(int equipment_id)
{
    return g_equipment_table[(u16)equipment_id].rank;
}

/* Return the unsigned price halfword at +0x08 before any quantity calculation. */
u16 equipment_get_price(s32 equipment_id)
{
    return g_equipment_table[(u16)equipment_id].price;
}

/* === Signed stat bonuses === */

/* Return the signed luck byte at +0x10. Equipment 132 uses this field too. */
s8 equipment_get_luck_bonus(s32 equipment_id)
{
    return g_equipment_table[(u16)equipment_id].luck;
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
        bonus = g_player_character_records[1].record.strength / 20;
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
        bonus = g_player_character_records[1].record.vitality / 20;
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
        bonus = g_player_character_records[1].record.intelligence / 20;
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
        bonus = g_player_character_records[1].record.mentality / 20;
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
        bonus = g_player_character_records[1].record.agility / 20;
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
        bonus = g_player_character_records[1].record.dexterity / 20;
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
    return g_equipment_table[(u16)equipment_id].physical_resist;
}

/* Return the signed air adjustment at +0x12 for elements 1, 9 and 13. */
s8 equipment_get_air_resistance_bonus(s32 equipment_id)
{
    return g_equipment_table[(u16)equipment_id].air_resist;
}

/* Return the signed fire adjustment at +0x13 for elements 2, 10 and 14. */
s8 equipment_get_fire_resistance_bonus(s32 equipment_id)
{
    return g_equipment_table[(u16)equipment_id].fire_resist;
}

/* Return the signed earth adjustment at +0x14 for elements 3 and 11. */
s8 equipment_get_earth_resistance_bonus(s32 equipment_id)
{
    return g_equipment_table[(u16)equipment_id].earth_resist;
}

/* Return the signed water adjustment at +0x15 for elements 4 and 12. */
s8 equipment_get_water_resistance_bonus(s32 equipment_id)
{
    return g_equipment_table[(u16)equipment_id].water_resist;
}

/* Return the signed virtue adjustment at +0x16 for element 5. */
s8 equipment_get_virtue_resistance_bonus(s32 equipment_id)
{
    return g_equipment_table[(u16)equipment_id].virtue_resist;
}

/* Return the signed bane adjustment at +0x17 for element 6. */
s8 equipment_get_bane_resistance_bonus(s32 equipment_id)
{
    return g_equipment_table[(u16)equipment_id].bane_resist;
}

/* === Packed growth bonuses === */

/*
 * Return bits 7 and 6 of +0x18 as a gain of 0 to 3. character_apply_level_up adds this
 * value once to max HP and once to strength per effective slot.
 */
u32 equipment_get_hp_growth_bonus(s32 equipment_id)
{
    /* For example, 0xB4 yields 2 for both stats, 1 for intelligence and 0 for agility. */
    return g_equipment_table[(u16)equipment_id].growth[0] >> 6;
}

/*
 * Return bits 5 and 4 of +0x18 as 0 to 3. Their stat is unresolved. The level routine
 * skips this pair.
 */
int func_00045800(int equipment_id)
{
    return (g_equipment_table[(u16)equipment_id].growth[0] >> 4) & 3;
}

/* Return intelligence growth from mask 0x0C at +0x18, scaled to 0 through 3. */
s32 equipment_get_intelligence_growth_bonus(s32 equipment_id)
{
    return (g_equipment_table[(u16)equipment_id].growth[0] >> 2) & 3;
}

/* Return agility growth from the low two bits of +0x18. */
s32 equipment_get_agility_growth_bonus(s32 equipment_id)
{
    return g_equipment_table[(u16)equipment_id].growth[0] & 3;
}

/* Return dexterity growth from the high two bits of +0x19. */
u32 equipment_get_dexterity_growth_bonus(s32 equipment_id)
{
    return g_equipment_table[(u16)equipment_id].growth[1] >> 6;
}

/* Return vitality growth from mask 0x30 at +0x19, scaled to 0 through 3. */
s32 equipment_get_vitality_growth_bonus(s32 equipment_id)
{
    return (g_equipment_table[(u16)equipment_id].growth[1] >> 4) & 3;
}

/* Return mentality growth from mask 0x0C at +0x19, scaled to 0 through 3. */
s32 equipment_get_mentality_growth_bonus(s32 equipment_id)
{
    return (g_equipment_table[(u16)equipment_id].growth[1] >> 2) & 3;
}

/*
 * Return luck growth from the low two bits of +0x19. Four slots can add up to 12 before
 * the level routine caps luck at 100.
 */
s32 equipment_get_luck_growth_bonus(s32 equipment_id)
{
    return g_equipment_table[(u16)equipment_id].growth[1] & 3;
}

/* === Class change purchases and equipment searches === */

/*
 * Return 1 if flag 0x80 at +0x1A is set, else 0. When a required default has a stock row
 * but no free copy, this bit blocks buying it during a class change.
 */
unsigned int equipment_get_class_change_purchase_block_flag(int equipment_id)
{
    return g_equipment_table[(u16)equipment_id].flags >> 7;
}

/*
 * Test the category of the supplied ID. Return 1 for categories 1 through 13 or 24 and 0
 * otherwise.
 */
static inline int has_weapon_type(int equipment_id)
{
    int type = g_equipment_table[(u16)equipment_id].category;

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
    if (g_equipment_table[item0].category == 23) {
        return item0;
    }

    if (g_equipment_table[item1].category == 23) {
        return item1;
    }

    if (g_equipment_table[item2].category == 23) {
        return item2;
    }

    return g_equipment_table[item3].category == 23 ? item3 : 0;
}

/* OB64 text uses \016 (0x0E) to start the narrow font and \017 (0x0F) to end it.
 * The sequence \020c (0x10 followed by c) inserts a narrow space. */
static const char s_equip_short_sword[12] = "Short Sword";
static const char s_equip_baldr_sword[12] = "Baldr Sword";
static const char s_equip_falchion[12] = "Falchion";
static const char s_equip_flamberge[12] = "Flamberge";
static const char s_equip_fafnir[8] = "Fafnir";
static const char s_equip_sum_mannus[12] = "Sum Mannus";
static const char s_equip_notos[8] = "Notos";
static const char s_equip_sword_of_firedrake[24] = "\016Sword of\020cFiredrake\017";
static const char s_equip_laevateinn[12] = "Laevateinn";
static const char s_equip_glamdring[12] = "Glamdring";
static const char s_equip_stone_sword[12] = "Stone Sword";
static const char s_equip_adamant_katana[20] = "\016Adamant\020cKatana\017";
static const char s_equip_ice_blade[12] = "Ice Blade";
static const char s_equip_nephrite_sword[20] = "\016Nephrite\020cSword\017";
static const char s_equip_blessed_sword[16] = "Blessed Sword";
static const char s_equip_penitence[12] = "Penitence";
static const char s_equip_oracion[8] = "Oracion";
static const char s_equip_evil_blade[12] = "Evil Blade";
static const char s_equip_dainslaif[12] = "Dainslaif";
static const char s_equip_noishs_promise[20] = "\016Noish's\020cPromise\017";
static const char s_equip_knoevlfer[12] = "Knoevlfer";
static const char s_equip_bastard_sword[20] = "\016Bastard\020cSword\017";
static const char s_equip_sword_of_tiamat[20] = "\016Sword of\020cTiamat\017";
static const char s_equip_claymore[12] = "Claymore";
static const char s_equip_balmung[8] = "Balmung";
static const char s_equip_glaive_of_champion[24] = "\016Glaive of\020cChampion\017";
static const char s_equip_sigmund[8] = "Sigmund";
static const char s_equip_matsukaze[12] = "Matsukaze";
static const char s_equip_iscandelvey[12] = "Iscandelvey";
static const char s_equip_kagari_bi[12] = "Kagari-bi";
static const char s_equip_gram[8] = "Gram";
static const char s_equip_yomogi_u[12] = "Yomogi-u";
static const char s_equip_malachite_sword[20] = "\016Malachite\020cSword\017";
static const char s_equip_yu_giri[8] = "Yu-giri";
static const char s_equip_chaladholg[12] = "Chaladholg";
static const char s_equip_kusanagi[12] = "Kusanagi";
static const char s_equip_durandel[12] = "Durandel";
static const char s_equip_ogre_blade[12] = "Ogre Blade";
static const char s_equip_sonic_blade[12] = "Sonic Blade";
static const char s_equip_rapier[8] = "Rapier";
static const char s_equip_main_gauche[12] = "Main Gauche";
static const char s_equip_sword_of_dragon_gem[24] = "\016Sword of\020cDragon Gem\017";
static const char s_equip_estoc[8] = "Estoc";
static const char s_equip_peridot_sword[16] = "Peridot Sword";
static const char s_equip_needle_of_light[20] = "\016Needle of\020cLight\017";
static const char s_equip_anbicion[12] = "Anbicion";
static const char s_equip_clau_solace[12] = "Clau Solace";
static const char s_equip_francisca[12] = "Francisca";
static const char s_equip_halt_hammer[12] = "Halt Hammer";
static const char s_equip_baldr_club[12] = "Baldr Club";
static const char s_equip_baldr_axe[12] = "Baldr Axe";
static const char s_equip_euros[8] = "Euros";
static const char s_equip_gramlock[12] = "Gramlock";
static const char s_equip_flame_flail[12] = "Flame Flail";
static const char s_equip_axe_of_wyrm[12] = "Axe of Wyrm";
static const char s_equip_aqua_hammer[12] = "Aqua Hammer";
static const char s_equip_frozen_axe[12] = "Frozen Axe";
static const char s_equip_celestial_hammer[20] = "\016Celestial\020cHammer\017";
static const char s_equip_evil_axe[12] = "Evil Axe";
static const char s_equip_bloody_cleaver[20] = "\016Bloody\020cCleaver\017";
static const char s_equip_warhammer[12] = "Warhammer";
static const char s_equip_paua_hammer[12] = "Paua Hammer";
static const char s_equip_heavy_axe[12] = "Heavy Axe";
static const char s_equip_mjollnir[12] = "Mjollnir";
static const char s_equip_boreas[8] = "Boreas";
static const char s_equip_prox[8] = "Prox";
static const char s_equip_sanscion[12] = "Sanscion";
static const char s_equip_yggdrasil[12] = "Yggdrasil";
static const char s_equip_urdarbrunn[12] = "Urdarbrunn";
static const char s_equip_rune_axe[12] = "Rune Axe";
static const char s_equip_satans_bullova[20] = "\016Satan's\020cBullova\017";
static const char s_equip_dagdas_hammer[20] = "\016Dagda's\020cHammer\017";
static const char s_equip_short_spear[12] = "Short Spear";
static const char s_equip_spear[8] = "Spear";
static const char s_equip_baldr_spear[12] = "Baldr Spear";
static const char s_equip_culnrikolnne[16] = "Culnrikolnne";
static const char s_equip_thunder_spear[20] = "\016Thunder\020cSpear\017";
static const char s_equip_zephyros[12] = "Zephyros";
static const char s_equip_volcaetus[12] = "Volcaetus";
static const char s_equip_ignis[8] = "Ignis";
static const char s_equip_earth_javelin[16] = "Earth Javelin";
static const char s_equip_osrics_spear[16] = "Osric's Spear";
static const char s_equip_bentisca[12] = "Bentisca";
static const char s_equip_holy_lance[12] = "Holy Lance";
static const char s_equip_lance_of_longinus[24] = "\016Lance of\020cLonginus\017";
static const char s_equip_evil_spear[12] = "Evil Spear";
static const char s_equip_brionac[8] = "Brionac";
static const char s_equip_leather_whip[16] = "Leather Whip";
static const char s_equip_rupture_rose[16] = "Rupture Rose";
static const char s_equip_whip_of_exorcism[20] = "\016Whip of\020cExorcism\017";
static const char s_equip_scourge_of_thor[20] = "\016Scourge of\020cThor\017";
static const char s_equip_holy_comet[12] = "Holy Comet";
static const char s_equip_blood_whip[12] = "Blood Whip";
static const char s_equip_iron_claw[12] = "Iron Claw";
static const char s_equip_baldr_claw[12] = "Baldr Claw";
static const char s_equip_touelno[8] = "Touelno";
static const char s_equip_lfal[8] = "Lfal";
static const char s_equip_berserk[8] = "Berserk";
static const char s_equip_cyanic_claw[12] = "Cyanic Claw";
static const char s_equip_vajra[8] = "Vajra";
static const char s_equip_black_cat[12] = "Black Cat";
static const char s_equip_short_bow[12] = "Short Bow";
static const char s_equip_great_bow[12] = "Great Bow";
static const char s_equip_baldr_bow[12] = "Baldr Bow";
static const char s_equip_composite_bow[16] = "Composite Bow";
static const char s_equip_bow_of_thunderbolt[24] = "\016Bow of\020cThunderbolt\017";
static const char s_equip_conflagrant_bow[20] = "\016Conflagrant\020cBow\017";
static const char s_equip_bow_of_sandstorm[20] = "\016Bow of\020cSandstorm\017";
static const char s_equip_bow_of_tundra[16] = "Bow of Tundra";
static const char s_equip_crescente[12] = "Crescente";
static const char s_equip_ytival[8] = "Ytival";
static const char s_equip_jiylgas_bow[16] = "Ji'ylga's Bow";
static const char s_equip_light_mace[12] = "Light Mace";
static const char s_equip_baldr_mace[12] = "Baldr Mace";
static const char s_equip_celestial_mace[16] = "Celestial Mace";
static const char s_equip_gambantein[12] = "Gambantein";
static const char s_equip_scipplay_staff[16] = "Scipplay Staff";
static const char s_equip_arc_wand[12] = "Arc Wand";
static const char s_equip_hraesvelg[12] = "Hraesvelg";
static const char s_equip_totila[8] = "Totila";
static const char s_equip_jormungand[12] = "Jormungand";
static const char s_equip_phorusgir[12] = "Phorusgir";
static const char s_equip_airgetlam[12] = "Airgetlam";
static const char s_equip_kerykeion[12] = "Kerykeion";
static const char s_equip_hemlock[8] = "Hemlock";
static const char s_equip_scepter[8] = "Scepter";
static const char s_equip_marionette[12] = "Marionette";
static const char s_equip_fool[8] = "Fool";
static const char s_equip_heavens_doll[16] = "Heaven's Doll";
static const char s_equip_lia_fail[12] = "Lia Fail";
static const char s_equip_doll_of_curse[16] = "Doll of Curse";
static const char s_equip_gallant_doll[16] = "Gallant Doll";
static const char s_equip_battle_fan[12] = "Battle Fan";
static const char s_equip_caldia[8] = "Caldia";
static const char s_equip_round_shield[16] = "Round Shield";
static const char s_equip_buckler[8] = "Buckler";
static const char s_equip_electric_shield[20] = "\016Electric\020cShield\017";
static const char s_equip_flame_shield[16] = "Flame Shield";
static const char s_equip_terra_shield[16] = "Terra Shield";
static const char s_equip_ice_shield[12] = "Ice Shield";
static const char s_equip_starry_sky[12] = "Starry Sky";
static const char s_equip_kite_shield[12] = "Kite Shield";
static const char s_equip_tower_shield[16] = "Tower Shield";
static const char s_equip_large_shield[16] = "Large Shield";
static const char s_equip_baldr_shield[16] = "Baldr Shield";
static const char s_equip_dragon_shield[16] = "Dragon Shield";
static const char s_equip_shield_of_nue[16] = "Shield of Nue";
static const char s_equip_shield_of_inferno[24] = "\016Shield of\020cInferno\017";
static const char s_equip_crystal_guard[16] = "Crystal Guard";
static const char s_equip_saints_shield[16] = "Saint's Shield";
static const char s_equip_ogre_shield[12] = "Ogre Shield";
static const char s_equip_hallowed_shield[20] = "\016Hallowed\020cShield\017";
static const char s_equip_half_armor[12] = "Half Armor";
static const char s_equip_cloth_armor[12] = "Cloth Armor";
static const char s_equip_leather_armor[20] = "\016Leather\020cArmor\017";
static const char s_equip_hard_leather[16] = "Hard Leather";
static const char s_equip_ninjas_garb[16] = "Ninja's Garb";
static const char s_equip_scale_armor[12] = "Scale Armor";
static const char s_equip_chain_mail[12] = "Chain Mail";
static const char s_equip_thunder_chain[16] = "Thunder Chain";
static const char s_equip_flame_leather[16] = "Flame Leather";
static const char s_equip_terra_armor[12] = "Terra Armor";
static const char s_equip_ice_chain[12] = "Ice Chain";
static const char s_equip_saints_garb[16] = "Saint's Garb";
static const char s_equip_idatens_mail[16] = "Idaten's Mail";
static const char s_equip_breast_leather[20] = "\016Breast\020cLeather\017";
static const char s_equip_breastplate[12] = "Breastplate";
static const char s_equip_plate_mail[12] = "Plate Mail";
static const char s_equip_baldr_mail[12] = "Baldr Mail";
static const char s_equip_titania_mail[16] = "Titania Mail";
static const char s_equip_peregrine_mail[16] = "Peregrine Mail";
static const char s_equip_phoenix_mail[16] = "Phoenix Mail";
static const char s_equip_nathalork_mail[16] = "Nathalork Mail";
static const char s_equip_hwail_mail[12] = "Hwail Mail";
static const char s_equip_angelic_armor[16] = "Angelic Armor";
static const char s_equip_bloodstained_armor[24] = "\016Bloodstained\020cArmor\017";
static const char s_equip_plate_armor[12] = "Plate Armor";
static const char s_equip_baldr_armor[12] = "Baldr Armor";
static const char s_equip_heavy_armor[12] = "Heavy Armor";
static const char s_equip_dragon_armor[16] = "Dragon Armor";
static const char s_equip_wind_armor[12] = "Wind Armor";
static const char s_equip_breidablick[12] = "Breidablick";
static const char s_equip_rune_plate[12] = "Rune Plate";
static const char s_equip_ogre_armor[12] = "Ogre Armor";
static const char s_equip_armor_of_death[20] = "\016Armor of\020cDeath\017";
static const char s_equip_southern_cross[20] = "\016Southern\020cCross\017";
static const char s_equip_jeulnelune[12] = "Jeulnelune";
static const char s_equip_diadoras_song[20] = "\016Diadora's\020cSong\017";
static const char s_equip_elem_plate[12] = "Elem Plate";
static const char s_equip_torn_cloth[12] = "Torn Cloth";
static const char s_equip_robe[8] = "Robe";
static const char s_equip_clerics_vestment[24] = "\016Cleric's\020cVestment\017";
static const char s_equip_magicians_robe[20] = "\016Magician's\020cRobe\017";
static const char s_equip_robe_of_the_wise[20] = "\016Robe of\020cthe Wise\017";
static const char s_equip_vestment_of_wind[20] = "\016Vestment of\020cWind\017";
static const char s_equip_vestment_of_flame[24] = "\016Vestment of\020cFlame\017";
static const char s_equip_phoenix_robe[16] = "Phoenix Robe";
static const char s_equip_vestment_of_earth[24] = "\016Vestment of\020cEarth\017";
static const char s_equip_vestment_of_water[24] = "\016Vestment of\020cWater\017";
static const char s_equip_cloak_of_oath[16] = "Cloak of Oath";
static const char s_equip_purified_robe[16] = "Purified Robe";
static const char s_equip_bloodstained_robe[24] = "\016Bloodstained\020cRobe\017";
static const char s_equip_robe_of_abyss[16] = "Robe of Abyss";
static const char s_equip_robe_of_devus[16] = "Robe of Devus";
static const char s_equip_old_clothing[16] = "Old Clothing";
static const char s_equip_plain_clothing[16] = "Plain Clothing";
static const char s_equip_witchs_dress[16] = "Witch's Dress";
static const char s_equip_fur_coat[12] = "Fur Coat";
static const char s_equip_pure_white_dress[20] = "\016Pure-White\020cDress\017";
static const char s_equip_feather_suit[16] = "Feather Suit";
static const char s_equip_heat_tex[12] = "Heat-Tex";
static const char s_equip_forest_tunic[16] = "Forest Tunic";
static const char s_equip_misty_coat[12] = "Misty Coat";
static const char s_equip_stardust[12] = "Stardust";
static const char s_equip_spell_robe[12] = "Spell Robe";
static const char s_equip_tiny_clothing[16] = "Tiny Clothing";
static const char s_equip_counts_garment[20] = "\016Count's\020cGarment\017";
static const char s_equip_quilted_cloth[16] = "Quilted Cloth";
static const char s_equip_royal_garb[12] = "Royal Garb";
static const char s_equip_iron_helm[12] = "Iron Helm";
static const char s_equip_bone_helm[12] = "Bone Helm";
static const char s_equip_armet[8] = "Armet";
static const char s_equip_baldr_helm[12] = "Baldr Helm";
static const char s_equip_dragon_helm[12] = "Dragon Helm";
static const char s_equip_helm_of_thunderclap[24] = "\016Helm of\020cThunderclap\017";
static const char s_equip_freude_helm[12] = "Freude Helm";
static const char s_equip_ogre_helm[12] = "Ogre Helm";
static const char s_equip_helm_of_the_fearless[24] = "\016Helm of the\020cFearless\017";
static const char s_equip_cross_helm[12] = "Cross Helm";
static const char s_equip_jelton_helm[12] = "Jelton Helm";
static const char s_equip_leather_hat[12] = "Leather Hat";
static const char s_equip_bandanna[12] = "Bandanna";
static const char s_equip_hachigane[12] = "Hachigane";
static const char s_equip_jin_gasa[12] = "Jin-gasa";
static const char s_equip_plumed_headband[20] = "\016Plumed\020cHeadband\017";
static const char s_equip_pointy_hat[12] = "Pointy Hat";
static const char s_equip_hannya_mask[12] = "Hannya Mask";
static const char s_equip_burning_band[16] = "Burning Band";
static const char s_equip_ice_bandanna[16] = "Ice Bandanna";
static const char s_equip_celestial_veil[16] = "Celestial Veil";
static const char s_equip_red_branch[12] = "Red Branch";
static const char s_equip_decoy_cap[12] = "Decoy Cap";
static const char s_equip_spellbook[12] = "Spellbook";
static const char s_equip_book_of_wind[16] = "Book of Wind";
static const char s_equip_book_of_flame[16] = "Book of Flame";
static const char s_equip_book_of_earth[16] = "Book of Earth";
static const char s_equip_book_of_water[16] = "Book of Water";
static const char s_equip_book_of_bane[16] = "Book of Bane";
static const char s_equip_tempest[8] = "Tempest";
static const char s_equip_annihilation[16] = "Annihilation";
static const char s_equip_meteor_strike[16] = "Meteor Strike";
static const char s_equip_white_mute[12] = "White Mute";
static const char s_equip_amulet[8] = "Amulet";
static const char s_equip_ring_of_eloquence[24] = "\016Ring of\020cEloquence\017";
static const char s_equip_firecrest[12] = "Firecrest";
static const char s_equip_bell_of_thunder[20] = "\016Bell of\020cThunder\017";
static const char s_equip_fang_of_firedrake[24] = "\016Fang of\020cFiredrake\017";
static const char s_equip_naga_ring[12] = "Naga Ring";
static const char s_equip_snow_orb[12] = "Snow Orb";
static const char s_equip_rosary[8] = "Rosary";
static const char s_equip_elders_sign[16] = "Elder's Sign";
static const char s_equip_feather_of_archangel[24] = "\016Feather of\020cArchangel\017";
static const char s_equip_ring_of_branding[20] = "\016Ring of\020cBranding\017";
static const char s_equip_angels_brooch[20] = "\016Angel's\020cBrooch\017";
static const char s_equip_rais_tear[12] = "Rai's Tear";
static const char s_equip_runic_cape[12] = "Runic Cape";
static const char s_equip_glass_pumpkin[16] = "Glass Pumpkin";
static const char s_equip_dream_tiara[12] = "Dream Tiara";
static const char s_equip_royal_crown[12] = "Royal Crown";
static const char s_equip_bloody_emblem[16] = "Bloody Emblem";
static const char s_equip_ring_of_the_dead[20] = "\016Ring of the\020cDead\017";
static const char s_equip_valiant_mantle[16] = "Valiant Mantle";
static const char s_equip_fur_lined_mantle[20] = "\016Fur-lined\020cMantle\017";
static const char s_equip_majestic_mantle[20] = "\016Majestic\020cMantle\017";
static const char s_equip_blue_sash[12] = "Blue Sash";
static const char s_equip_tunic[8] = "Tunic";
static const char s_equip_guard_tunic[12] = "Guard Tunic";

/*
 * EquipmentRecord (0x20 bytes), in initializer order
 *   name, category, element, rank, pad_07, price,
 *   strength, intelligence, agility, dexterity, vitality, mentality,
 *   luck, physical_resist, air_resist, fire_resist, earth_resist, water_resist,
 *   virtue_resist, bane_resist, growth[2], flags, inflict, protect, pad_1D[3]
 */
const EquipmentRecord g_equipment_table[] = {
    /* 0: - */ { (s8 *)g_resident_names.dash_equipment, 255, 255, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 1: Short Sword */ { (s8 *)s_equip_short_sword, 1, 0, 1, 0, 20, 3, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 2: Baldr Sword */ { (s8 *)s_equip_baldr_sword, 1, 0, 2, 0, 150, 5, 3, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 3: Falchion */ { (s8 *)s_equip_falchion, 1, 0, 3, 0, 400, 8, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 4: Flamberge */ { (s8 *)s_equip_flamberge, 1, 0, 9, 0, 1400, 18, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 5: Fafnir */ { (s8 *)s_equip_fafnir, 1, 0, 10, 0, 1850, 22, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 1, 0, { 0, 0, 0 } },
    /* 6: Sum Mannus */ { (s8 *)s_equip_sum_mannus, 1, 1, 5, 0, 500, 11, 0, 0, 0, 0, 0,
        0, 0, -1, 0, 4, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 7: Notos */ { (s8 *)s_equip_notos, 1, 1, 9, 0, 1750, 19, 0, 5, 0, 0, 0,
        0, 0, -2, 0, 7, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 8: Sword of Firedrake */ { (s8 *)s_equip_sword_of_firedrake, 1, 2, 5, 0, 300, 8, 0, 0, 0, 0, 0,
        0, 0, 0, -1, 0, 4, 0, 0, { 0, 0 }, 0, 1, 0, { 0, 0, 0 } },
    /* 9: Laevateinn */ { (s8 *)s_equip_laevateinn, 1, 2, 9, 0, 1600, 18, 0, 0, 0, 0, 0,
        0, 0, 0, -3, 0, 8, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 10: Glamdring */ { (s8 *)s_equip_glamdring, 1, 2, 3, 0, 400, 9, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 3, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 11: Stone Sword */ { (s8 *)s_equip_stone_sword, 1, 3, 4, 0, 200, 7, 0, 0, 0, 5, 0,
        0, 0, 4, 0, -1, 0, 0, 0, { 0, 16 }, 0, 0, 0, { 0, 0, 0 } },
    /* 12: Adamant Katana */ { (s8 *)s_equip_adamant_katana, 1, 3, 8, 0, 1500, 16, 0, 0, 0, 0, 0,
        0, 0, 8, 0, -3, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 13: Ice Blade */ { (s8 *)s_equip_ice_blade, 1, 4, 6, 0, 600, 13, 0, 0, 0, 0, 0,
        0, 0, 0, 4, 0, -1, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 14: Nephrite Sword */ { (s8 *)s_equip_nephrite_sword, 1, 4, 8, 0, 1600, 18, 0, 0, 0, 0, 0,
        0, 0, 0, 8, 0, -3, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 15: Blessed Sword */ { (s8 *)s_equip_blessed_sword, 1, 5, 4, 0, 400, 9, 3, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 3, { 0, 0 }, 0, 16, 0, { 0, 0, 0 } },
    /* 16: Penitence */ { (s8 *)s_equip_penitence, 1, 5, 8, 0, 1500, 18, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, -1, 4, { 0, 0 }, 0, 16, 0, { 0, 0, 0 } },
    /* 17: Oracion */ { (s8 *)s_equip_oracion, 1, 5, 10, 0, 2100, 21, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, -3, 8, { 0, 4 }, 0, 16, 0, { 0, 0, 0 } },
    /* 18: Evil Blade */ { (s8 *)s_equip_evil_blade, 1, 6, 8, 0, 1500, 17, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 8, -3, { 0, 0 }, 0, 2, 0, { 0, 0, 0 } },
    /* 19: Dainslaif */ { (s8 *)s_equip_dainslaif, 1, 6, 6, 0, 850, 14, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 4, -1, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 20: Noish's Promise */ { (s8 *)s_equip_noishs_promise, 1, 0, 11, 0, 3500, 15, 0, 0, 0, 0, 11,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 21: Knoevlfer */ { (s8 *)s_equip_knoevlfer, 1, 0, 0, 0, 600, 12, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 22: Bastard Sword */ { (s8 *)s_equip_bastard_sword, 2, 0, 1, 0, 180, 6, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 23: Sword of Tiamat */ { (s8 *)s_equip_sword_of_tiamat, 2, 0, 2, 0, 1200, 15, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 128, 1, 0, { 0, 0, 0 } },
    /* 24: Claymore */ { (s8 *)s_equip_claymore, 2, 0, 2, 0, 360, 9, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 25: Balmung */ { (s8 *)s_equip_balmung, 2, 0, 9, 0, 1750, 19, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 1, 0, { 0, 0, 0 } },
    /* 26: Glaive of Champion */ { (s8 *)s_equip_glaive_of_champion, 2, 0, 3, 0, 500, 11, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 27: Sigmund */ { (s8 *)s_equip_sigmund, 2, 1, 7, 0, 650, 14, 0, 0, 0, 0, 0,
        0, 0, -3, 0, 8, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 28: Matsukaze */ { (s8 *)s_equip_matsukaze, 2, 1, 4, 0, 650, 12, 0, 0, 4, 0, 0,
        0, 0, -1, 0, 4, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 29: Iscandelvey */ { (s8 *)s_equip_iscandelvey, 2, 2, 8, 0, 1250, 16, 0, 0, 0, 0, 0,
        0, 0, 0, -3, 0, 8, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 30: Kagari-bi */ { (s8 *)s_equip_kagari_bi, 2, 2, 5, 0, 750, 13, 0, 0, 4, 0, 0,
        0, 0, 0, -1, 0, 4, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 31: Gram */ { (s8 *)s_equip_gram, 2, 3, 6, 0, 750, 13, 0, 0, 0, 0, 0,
        0, 0, 8, 0, -3, 0, 0, 0, { 0, 0 }, 0, 1, 0, { 0, 0, 0 } },
    /* 32: Yomogi-u */ { (s8 *)s_equip_yomogi_u, 2, 3, 2, 0, 300, 7, 0, 0, 3, 0, 0,
        0, 0, 4, 0, -1, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 33: Malachite Sword */ { (s8 *)s_equip_malachite_sword, 2, 4, 4, 0, 650, 12, 0, 0, 0, 0, 0,
        0, 0, 0, 4, 0, -1, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 34: Yu-giri */ { (s8 *)s_equip_yu_giri, 2, 4, 8, 0, 1500, 17, 0, 0, 5, 0, 0,
        0, 0, 0, 8, 0, -3, 0, 0, { 0, 64 }, 0, 0, 0, { 0, 0, 0 } },
    /* 35: Chaladholg */ { (s8 *)s_equip_chaladholg, 2, 5, 10, 0, 2100, 22, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, -4, 10, { 0, 0 }, 0, 16, 0, { 0, 0, 0 } },
    /* 36: Kusanagi */ { (s8 *)s_equip_kusanagi, 2, 5, 3, 0, 550, 11, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 2, { 0, 0 }, 0, 16, 0, { 0, 0, 0 } },
    /* 37: Durandel */ { (s8 *)s_equip_durandel, 2, 6, 6, 0, 700, 14, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 8, -3, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 38: Ogre Blade */ { (s8 *)s_equip_ogre_blade, 2, 6, 11, 0, 2550, 25, 252, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 15, -10, { 16, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 39: Sonic Blade */ { (s8 *)s_equip_sonic_blade, 2, 0, 0, 0, 1000, 15, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 40: Rapier */ { (s8 *)s_equip_rapier, 3, 0, 1, 0, 30, 4, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 41: Main Gauche */ { (s8 *)s_equip_main_gauche, 3, 0, 3, 0, 400, 8, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 42: Sword of Dragon Gem */ { (s8 *)s_equip_sword_of_dragon_gem, 3, 0, 4, 0, 600, 13, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 43: Estoc */ { (s8 *)s_equip_estoc, 3, 0, 2, 0, 250, 6, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 44: Peridot Sword */ { (s8 *)s_equip_peridot_sword, 3, 4, 2, 0, 350, 7, 0, 0, 0, 0, 0,
        0, 0, 0, 4, 0, -1, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 45: Needle of Light */ { (s8 *)s_equip_needle_of_light, 3, 5, 2, 0, 350, 7, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 3, { 0, 0 }, 0, 16, 0, { 0, 0, 0 } },
    /* 46: Anbicion */ { (s8 *)s_equip_anbicion, 3, 5, 5, 0, 1600, 17, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, -3, 8, { 1, 0 }, 0, 16, 0, { 0, 0, 0 } },
    /* 47: Clau Solace */ { (s8 *)s_equip_clau_solace, 3, 5, 0, 0, 500, 6, 0, 0, 0, 0, 2,
        0, 0, 0, 0, 0, 0, -2, 7, { 0, 0 }, 128, 16, 0, { 0, 0, 0 } },
    /* 48: Francisca */ { (s8 *)s_equip_francisca, 4, 0, 1, 0, 130, 5, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 49: Halt Hammer */ { (s8 *)s_equip_halt_hammer, 4, 0, 1, 0, 110, 4, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 50: Baldr Club */ { (s8 *)s_equip_baldr_club, 4, 0, 2, 0, 220, 6, 3, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 51: Baldr Axe */ { (s8 *)s_equip_baldr_axe, 4, 0, 2, 0, 300, 7, 3, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 52: Euros */ { (s8 *)s_equip_euros, 4, 1, 4, 0, 1050, 16, 0, 5, 0, 0, 0,
        0, 0, -1, 0, 6, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 53: Gramlock */ { (s8 *)s_equip_gramlock, 4, 2, 6, 0, 2250, 23, 0, 0, 0, 0, 0,
        0, 0, 0, -5, 0, 15, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 54: Flame Flail */ { (s8 *)s_equip_flame_flail, 4, 2, 3, 0, 490, 10, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 3, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 55: Axe of Wyrm */ { (s8 *)s_equip_axe_of_wyrm, 4, 3, 5, 0, 1550, 18, 0, 0, 0, 0, 0,
        0, 0, 0, 0, -3, 0, 0, 0, { 0, 0 }, 0, 1, 0, { 0, 0, 0 } },
    /* 56: Aqua Hammer */ { (s8 *)s_equip_aqua_hammer, 4, 4, 4, 0, 900, 15, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, -3, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 57: Frozen Axe */ { (s8 *)s_equip_frozen_axe, 4, 4, 3, 0, 500, 11, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, -1, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 58: Celestial Hammer */ { (s8 *)s_equip_celestial_hammer, 4, 5, 5, 0, 1800, 19, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, -3, 0, { 0, 0 }, 0, 16, 0, { 0, 0, 0 } },
    /* 59: Evil Axe */ { (s8 *)s_equip_evil_axe, 4, 6, 3, 0, 410, 8, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 3, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 60: Bloody Cleaver */ { (s8 *)s_equip_bloody_cleaver, 4, 6, 6, 0, 2200, 21, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 10, -4, { 64, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 61: Warhammer */ { (s8 *)s_equip_warhammer, 5, 0, 1, 0, 210, 7, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 62: Paua Hammer */ { (s8 *)s_equip_paua_hammer, 5, 0, 6, 0, 600, 13, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 63: Heavy Axe */ { (s8 *)s_equip_heavy_axe, 5, 0, 9, 0, 2350, 23, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 16, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 64: Mjollnir */ { (s8 *)s_equip_mjollnir, 5, 1, 4, 0, 420, 10, 0, 0, 0, 0, 0,
        0, 0, -1, 0, 4, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 65: Boreas */ { (s8 *)s_equip_boreas, 5, 1, 7, 0, 1500, 17, 0, 5, 0, 0, 0,
        0, 0, -3, 0, 8, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 66: Prox */ { (s8 *)s_equip_prox, 5, 2, 3, 0, 450, 9, 0, 0, 0, 0, 0,
        0, 0, 0, -1, 0, 4, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 67: Sanscion */ { (s8 *)s_equip_sanscion, 5, 3, 5, 0, 550, 11, 0, 0, 0, 0, 0,
        0, 0, 4, 0, -1, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 68: Yggdrasil */ { (s8 *)s_equip_yggdrasil, 5, 3, 7, 0, 1700, 18, 0, 0, 0, 0, 0,
        0, 0, 10, 0, -4, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 69: Urdarbrunn */ { (s8 *)s_equip_urdarbrunn, 5, 4, 5, 0, 450, 9, 0, 0, 0, 0, 0,
        0, 0, 0, 3, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 70: Rune Axe */ { (s8 *)s_equip_rune_axe, 5, 5, 8, 0, 2000, 21, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, -4, 10, { 0, 0 }, 0, 16, 0, { 0, 0, 0 } },
    /* 71: Satan's Bullova */ { (s8 *)s_equip_satans_bullova, 5, 6, 2, 0, 360, 8, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 3, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 72: Dagda's Hammer */ { (s8 *)s_equip_dagdas_hammer, 5, 6, 10, 0, 2500, 26, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 15, -5, { 0, 0 }, 0, 4, 0, { 0, 0, 0 } },
    /* 73: Short Spear */ { (s8 *)s_equip_short_spear, 7, 0, 0, 0, 0, 3, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 74: Spear */ { (s8 *)s_equip_spear, 7, 0, 1, 0, 150, 5, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 75: Baldr Spear */ { (s8 *)s_equip_baldr_spear, 7, 0, 2, 0, 230, 7, 3, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 76: Culnrikolnne */ { (s8 *)s_equip_culnrikolnne, 7, 0, 6, 0, 750, 15, 2, 0, 0, 0, 0,
        1, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 77: Thunder Spear */ { (s8 *)s_equip_thunder_spear, 7, 1, 2, 0, 320, 7, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 3, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 78: Zephyros */ { (s8 *)s_equip_zephyros, 7, 1, 5, 0, 750, 12, 0, 5, 0, 0, 0,
        0, 0, 0, 0, 6, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 79: Volcaetus */ { (s8 *)s_equip_volcaetus, 7, 2, 3, 0, 460, 9, 0, 0, 0, 0, 0,
        0, 0, 0, -1, 0, 4, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 80: Ignis */ { (s8 *)s_equip_ignis, 7, 2, 9, 0, 2000, 21, 0, 0, 0, 0, 0,
        0, 0, 0, -3, 0, 8, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 81: Earth Javelin */ { (s8 *)s_equip_earth_javelin, 7, 3, 4, 0, 550, 12, 0, 0, 0, 0, 0,
        0, 0, 8, 0, -3, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 82: Osric's Spear */ { (s8 *)s_equip_osrics_spear, 7, 4, 2, 0, 410, 8, 0, 0, 0, 0, 0,
        0, 0, 0, 4, 0, -1, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 83: Bentisca */ { (s8 *)s_equip_bentisca, 7, 4, 5, 0, 650, 14, 0, 0, 0, 0, 0,
        0, 0, 0, 8, 0, -3, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 84: Holy Lance */ { (s8 *)s_equip_holy_lance, 7, 5, 8, 0, 1600, 18, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, -3, 8, { 0, 0 }, 0, 16, 0, { 0, 0, 0 } },
    /* 85: Lance of Longinus */ { (s8 *)s_equip_lance_of_longinus, 7, 5, 6, 0, 1300, 16, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, -1, 4, { 0, 0 }, 0, 16, 0, { 0, 0, 0 } },
    /* 86: Evil Spear */ { (s8 *)s_equip_evil_spear, 7, 6, 7, 0, 1500, 17, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 6, -2, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 87: Brionac */ { (s8 *)s_equip_brionac, 7, 6, 10, 0, 2300, 24, 6, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 10, -4, { 64, 0 }, 0, 2, 0, { 0, 0, 0 } },
    /* 88: Leather Whip */ { (s8 *)s_equip_leather_whip, 8, 0, 1, 0, 60, 4, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 89: Rupture Rose */ { (s8 *)s_equip_rupture_rose, 8, 0, 2, 0, 120, 5, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 90: Whip of Exorcism */ { (s8 *)s_equip_whip_of_exorcism, 8, 0, 3, 0, 210, 7, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 91: Scourge of Thor */ { (s8 *)s_equip_scourge_of_thor, 8, 1, 6, 0, 380, 9, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 3, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 92: Holy Comet */ { (s8 *)s_equip_holy_comet, 8, 5, 4, 0, 410, 11, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, -1, 4, { 0, 0 }, 0, 16, 0, { 0, 0, 0 } },
    /* 93: Blood Whip */ { (s8 *)s_equip_blood_whip, 8, 6, 5, 0, 800, 13, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 4, -1, { 1, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 94: Iron Claw */ { (s8 *)s_equip_iron_claw, 9, 0, 1, 0, 170, 5, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 95: Baldr Claw */ { (s8 *)s_equip_baldr_claw, 9, 0, 2, 0, 280, 7, 3, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 96: Touelno */ { (s8 *)s_equip_touelno, 9, 1, 4, 0, 550, 12, 0, 0, 0, 0, 0,
        0, 0, -1, 0, 4, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 97: Lfal */ { (s8 *)s_equip_lfal, 9, 2, 5, 0, 700, 14, 0, 0, 0, 0, 0,
        0, 0, 0, -1, 0, 4, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 98: Berserk */ { (s8 *)s_equip_berserk, 9, 3, 4, 0, 600, 13, 0, 0, 0, 0, 0,
        0, 0, 4, 0, -1, 0, 0, 0, { 0, 16 }, 0, 0, 0, { 0, 0, 0 } },
    /* 99: Cyanic Claw */ { (s8 *)s_equip_cyanic_claw, 9, 4, 2, 0, 320, 8, 0, 0, 0, 0, 0,
        0, 0, 0, 4, 0, -1, 0, 0, { 0, 0 }, 0, 1, 0, { 0, 0, 0 } },
    /* 100: Vajra */ { (s8 *)s_equip_vajra, 9, 5, 6, 0, 1550, 17, 5, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, -1, 4, { 0, 0 }, 0, 16, 0, { 0, 0, 0 } },
    /* 101: Black Cat */ { (s8 *)s_equip_black_cat, 9, 6, 3, 0, 500, 11, 0, 0, 0, 0, 0,
        -2, 0, 0, 0, 0, 0, 4, -1, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 102: Short Bow */ { (s8 *)s_equip_short_bow, 10, 0, 1, 0, 30, 3, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 103: Great Bow */ { (s8 *)s_equip_great_bow, 10, 0, 2, 0, 90, 4, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 104: Baldr Bow */ { (s8 *)s_equip_baldr_bow, 10, 0, 3, 0, 160, 6, 3, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 105: Composite Bow */ { (s8 *)s_equip_composite_bow, 10, 0, 6, 0, 550, 10, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 106: Bow of Thunderbolt */ { (s8 *)s_equip_bow_of_thunderbolt, 10, 1, 5, 0, 490, 9, 0, 0, 0, 0, 0,
        0, 0, -3, 0, 8, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 107: Conflagrant Bow */ { (s8 *)s_equip_conflagrant_bow, 10, 2, 7, 0, 620, 12, 0, 0, 0, 0, 0,
        0, 0, 0, -3, 0, 8, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 108: Bow of Sandstorm */ { (s8 *)s_equip_bow_of_sandstorm, 10, 3, 4, 0, 420, 8, 0, 0, 0, 0, 0,
        0, 0, 8, 0, -3, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 109: Bow of Tundra */ { (s8 *)s_equip_bow_of_tundra, 10, 4, 8, 0, 700, 14, 0, 0, 0, 0, 0,
        0, 0, 0, 8, 0, -3, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 110: Crescente */ { (s8 *)s_equip_crescente, 10, 5, 9, 0, 850, 15, 0, 0, 4, 0, 0,
        0, 0, 0, 0, 0, 0, -3, 8, { 0, 64 }, 0, 16, 0, { 0, 0, 0 } },
    /* 111: Ytival */ { (s8 *)s_equip_ytival, 10, 5, 3, 0, 270, 7, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, -4, 10, { 0, 0 }, 0, 16, 0, { 0, 0, 0 } },
    /* 112: Ji'ylga's Bow */ { (s8 *)s_equip_jiylgas_bow, 10, 6, 10, 0, 1150, 16, 254, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 10, -4, { 0, 0 }, 0, 8, 0, { 0, 0, 0 } },
    /* 113: Light Mace */ { (s8 *)s_equip_light_mace, 11, 0, 1, 0, 30, 2, 3, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 114: Baldr Mace */ { (s8 *)s_equip_baldr_mace, 11, 0, 2, 0, 180, 3, 5, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 115: Celestial Mace */ { (s8 *)s_equip_celestial_mace, 11, 5, 2, 0, 600, 4, 9, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, -1, 4, { 0, 0 }, 0, 16, 0, { 0, 0, 0 } },
    /* 116: Gambantein */ { (s8 *)s_equip_gambantein, 11, 5, 3, 0, 1550, 3, 13, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, -3, 8, { 4, 0 }, 0, 16, 0, { 0, 0, 0 } },
    /* 117: Scipplay Staff */ { (s8 *)s_equip_scipplay_staff, 12, 0, 1, 0, 20, 1, 3, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 118: Arc Wand */ { (s8 *)s_equip_arc_wand, 12, 0, 2, 0, 150, 3, 5, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 119: Hraesvelg */ { (s8 *)s_equip_hraesvelg, 12, 1, 3, 0, 340, 4, 7, 0, 0, 0, 0,
        0, 0, -3, 0, 8, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 120: Totila */ { (s8 *)s_equip_totila, 12, 2, 4, 0, 420, 6, 8, 0, 0, 0, 0,
        0, 0, 0, -3, 0, 8, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 121: Jormungand */ { (s8 *)s_equip_jormungand, 12, 3, 7, 0, 2100, 4, 15, 0, 0, 0, 0,
        0, 0, 8, 0, -3, 0, 0, 0, { 0, 4 }, 0, 0, 0, { 0, 0, 0 } },
    /* 122: Phorusgir */ { (s8 *)s_equip_phorusgir, 12, 4, 5, 0, 750, 4, 10, 0, 0, 0, 0,
        0, 0, 0, 8, 0, -3, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 123: Airgetlam */ { (s8 *)s_equip_airgetlam, 12, 5, 6, 0, 1400, 5, 12, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, -3, 8, { 4, 0 }, 0, 16, 0, { 0, 0, 0 } },
    /* 124: Kerykeion */ { (s8 *)s_equip_kerykeion, 12, 6, 3, 0, 330, 4, 7, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 8, -3, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 125: Hemlock */ { (s8 *)s_equip_hemlock, 12, 3, 0, 0, 800, 3, 11, 0, 0, 0, 1,
        0, 0, 6, 0, -2, 0, 0, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 126: Scepter */ { (s8 *)s_equip_scepter, 12, 0, 0, 0, 550, 1, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 127: Marionette */ { (s8 *)s_equip_marionette, 13, 0, 1, 0, 120, 5, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 128: Fool */ { (s8 *)s_equip_fool, 13, 0, 2, 0, 320, 7, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 129: Heaven's Doll */ { (s8 *)s_equip_heavens_doll, 13, 5, 3, 0, 430, 9, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, -3, 8, { 0, 0 }, 0, 16, 0, { 0, 0, 0 } },
    /* 130: Lia Fail */ { (s8 *)s_equip_lia_fail, 13, 5, 5, 0, 900, 13, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, -4, 10, { 0, 0 }, 0, 16, 0, { 0, 0, 0 } },
    /* 131: Doll of Curse */ { (s8 *)s_equip_doll_of_curse, 13, 6, 4, 0, 600, 10, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 8, -3, { 0, 0 }, 0, 4, 0, { 0, 0, 0 } },
    /* 132: Gallant Doll */ { (s8 *)s_equip_gallant_doll, 13, 16, 6, 0, 20, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 133: Battle Fan */ { (s8 *)s_equip_battle_fan, 24, 0, 1, 0, 750, 4, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 134: Caldia */ { (s8 *)s_equip_caldia, 24, 5, 2, 0, 1250, 7, 0, 5, 0, 0, 0,
        4, 0, 0, 0, 0, 0, -1, 4, { 0, 0 }, 128, 16, 0, { 0, 0, 0 } },
    /* 135: Round Shield */ { (s8 *)s_equip_round_shield, 14, 0, 1, 0, 20, 0, 0, 0, 0, 0, 0,
        0, 2, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 136: Buckler */ { (s8 *)s_equip_buckler, 14, 0, 2, 0, 40, 0, 0, 0, 0, 0, 0,
        0, 5, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 137: Electric Shield */ { (s8 *)s_equip_electric_shield, 14, 1, 3, 0, 150, 0, 0, 0, 0, 0, 0,
        0, 8, -3, 0, 8, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 138: Flame Shield */ { (s8 *)s_equip_flame_shield, 14, 2, 3, 0, 150, 0, 0, 0, 0, 0, 0,
        0, 8, 0, -3, 0, 8, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 139: Terra Shield */ { (s8 *)s_equip_terra_shield, 14, 3, 3, 0, 150, 0, 0, 0, 0, 0, 0,
        0, 8, 8, 0, -3, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 140: Ice Shield */ { (s8 *)s_equip_ice_shield, 14, 4, 3, 0, 150, 0, 0, 0, 0, 0, 0,
        0, 8, 0, 8, 0, -3, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 141: Starry Sky */ { (s8 *)s_equip_starry_sky, 14, 5, 4, 0, 1900, 0, 0, 0, 0, 0, 0,
        0, 12, 0, 0, 0, 0, -12, 50, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 142: Kite Shield */ { (s8 *)s_equip_kite_shield, 15, 0, 1, 0, 70, 0, 0, 0, 0, 0, 0,
        0, 8, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 143: Tower Shield */ { (s8 *)s_equip_tower_shield, 15, 0, 3, 0, 350, 0, 0, 0, 0, 0, 0,
        0, 16, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 144: Large Shield */ { (s8 *)s_equip_large_shield, 15, 0, 2, 0, 180, 0, 0, 0, 0, 0, 0,
        0, 10, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 145: Baldr Shield */ { (s8 *)s_equip_baldr_shield, 15, 0, 4, 0, 250, 0, 3, 0, 0, 0, 0,
        0, 12, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 146: Dragon Shield */ { (s8 *)s_equip_dragon_shield, 15, 0, 7, 0, 260, 0, 0, 0, 0, 0, 0,
        0, 10, 0, 4, 0, 0, 0, 0, { 0, 0 }, 0, 0, 1, { 0, 0, 0 } },
    /* 147: Shield of Nue */ { (s8 *)s_equip_shield_of_nue, 15, 1, 5, 0, 500, 0, 0, 0, 0, 0, 0,
        0, 12, -3, 0, 8, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 148: Shield of Inferno */ { (s8 *)s_equip_shield_of_inferno, 15, 2, 6, 0, 500, 0, 0, 0, 0, 0, 0,
        0, 12, 2, -3, 0, 7, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 149: Crystal Guard */ { (s8 *)s_equip_crystal_guard, 15, 4, 8, 0, 500, 0, 0, 0, 0, 0, 0,
        0, 12, 0, 8, 0, -3, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 150: Saint's Shield */ { (s8 *)s_equip_saints_shield, 15, 5, 9, 0, 1750, 0, 0, 0, 0, 0, 4,
        0, 15, 0, 0, 0, 0, -5, 15, { 0, 4 }, 0, 0, 4, { 0, 0, 0 } },
    /* 151: Ogre Shield */ { (s8 *)s_equip_ogre_shield, 15, 6, 10, 0, 2100, 10, 251, 0, 0, 0, 0,
        0, 20, 0, 0, 0, 0, 10, -5, { 16, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 152: Hallowed Shield */ { (s8 *)s_equip_hallowed_shield, 15, 3, 5, 0, 2250, 0, 0, 0, 0, 0, 0,
        0, 6, 2, 0, 0, 0, 0, 0, { 0, 0 }, 128, 0, 46, { 0, 0, 0 } },
    /* 153: Half Armor */ { (s8 *)s_equip_half_armor, 16, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 1, 0, 0, 0, 0, 0, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 154: Cloth Armor */ { (s8 *)s_equip_cloth_armor, 16, 0, 2, 0, 20, 0, 0, 0, 2, 0, 2,
        0, 1, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 155: Leather Armor */ { (s8 *)s_equip_leather_armor, 16, 0, 2, 0, 60, 0, 0, 0, 0, 0, 0,
        0, 3, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 156: Hard Leather */ { (s8 *)s_equip_hard_leather, 16, 0, 3, 0, 150, 0, 0, 0, 0, 0, 0,
        0, 6, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 157: Ninja's Garb */ { (s8 *)s_equip_ninjas_garb, 16, 0, 2, 0, 50, 0, 0, 2, 0, 0, 0,
        0, 3, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 158: Scale Armor */ { (s8 *)s_equip_scale_armor, 16, 0, 3, 0, 200, 0, 0, 0, 0, 0, 0,
        0, 7, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 159: Chain Mail */ { (s8 *)s_equip_chain_mail, 16, 0, 2, 0, 120, 0, 0, 0, 0, 0, 0,
        0, 5, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 160: Thunder Chain */ { (s8 *)s_equip_thunder_chain, 16, 1, 4, 0, 350, 0, 0, 0, 0, 0, 0,
        0, 8, -2, 0, 5, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 161: Flame Leather */ { (s8 *)s_equip_flame_leather, 16, 2, 4, 0, 250, 0, 0, 0, 0, 0, 0,
        0, 8, 0, -3, 0, 8, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 162: Terra Armor */ { (s8 *)s_equip_terra_armor, 16, 3, 4, 0, 250, 0, 0, 0, 0, 0, 0,
        0, 9, 8, 0, -3, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 163: Ice Chain */ { (s8 *)s_equip_ice_chain, 16, 4, 4, 0, 350, 0, 0, 0, 0, 0, 0,
        0, 8, 0, 5, 0, -2, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 164: Saint's Garb */ { (s8 *)s_equip_saints_garb, 16, 5, 5, 0, 750, 0, 0, 0, 0, 0, 4,
        0, 12, 0, 0, 0, 0, -5, 10, { 64, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 165: Idaten's Mail */ { (s8 *)s_equip_idatens_mail, 16, 1, 6, 0, 1500, 0, 0, 13, 0, 0, 0,
        0, 11, -3, 0, 7, 0, 0, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 166: Breast Leather */ { (s8 *)s_equip_breast_leather, 16, 0, 0, 0, 150, 0, 0, 0, 0, 0, 0,
        0, 3, 0, 0, 0, 0, 0, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 167: Breastplate */ { (s8 *)s_equip_breastplate, 17, 0, 1, 0, 180, 0, 0, 0, 0, 0, 0,
        0, 8, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 168: Plate Mail */ { (s8 *)s_equip_plate_mail, 17, 0, 2, 0, 210, 0, 0, 0, 0, 0, 0,
        0, 9, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 169: Baldr Mail */ { (s8 *)s_equip_baldr_mail, 17, 0, 3, 0, 250, 0, 3, 0, 0, 0, 0,
        0, 11, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 170: Titania Mail */ { (s8 *)s_equip_titania_mail, 17, 0, 5, 0, 750, 0, 0, 4, 0, 0, 0,
        0, 13, 0, 0, 0, 0, 0, 0, { 0, 16 }, 0, 0, 0, { 0, 0, 0 } },
    /* 171: Peregrine Mail */ { (s8 *)s_equip_peregrine_mail, 17, 1, 4, 0, 900, 0, 0, 0, 0, 0, 0,
        0, 15, -4, 0, 10, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 172: Phoenix Mail */ { (s8 *)s_equip_phoenix_mail, 17, 2, 4, 0, 900, 0, 0, 0, 0, 0, 0,
        0, 15, 0, -4, 0, 10, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 173: Nathalork Mail */ { (s8 *)s_equip_nathalork_mail, 17, 3, 4, 0, 900, 0, 0, 0, 0, 0, 0,
        0, 15, 10, 0, -4, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 174: Hwail Mail */ { (s8 *)s_equip_hwail_mail, 17, 4, 4, 0, 900, 0, 0, 0, 0, 0, 0,
        0, 15, 0, 10, 0, -4, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 175: Angelic Armor */ { (s8 *)s_equip_angelic_armor, 17, 5, 6, 0, 1500, 0, 0, 0, 0, 0, 6,
        0, 18, 0, 0, 0, 0, -5, 12, { 0, 4 }, 0, 0, 0, { 0, 0, 0 } },
    /* 176: Bloodstained Armor */ { (s8 *)s_equip_bloodstained_armor, 17, 6, 5, 0, 1500, 0, 0, 0, 0, 0, 0,
        0, 17, 0, 0, 0, 0, 15, -5, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 177: Plate Armor */ { (s8 *)s_equip_plate_armor, 18, 0, 1, 0, 230, 0, 0, 0, 0, 0, 0,
        0, 11, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 178: Baldr Armor */ { (s8 *)s_equip_baldr_armor, 18, 0, 2, 0, 420, 0, 3, 0, 0, 0, 0,
        0, 13, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 179: Heavy Armor */ { (s8 *)s_equip_heavy_armor, 18, 0, 2, 0, 650, 0, 0, 0, 0, 0, 0,
        0, 15, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 180: Dragon Armor */ { (s8 *)s_equip_dragon_armor, 18, 0, 3, 0, 800, 0, 0, 0, 0, 0, 0,
        0, 13, 0, 4, 0, 0, 0, 0, { 0, 0 }, 128, 0, 1, { 0, 0, 0 } },
    /* 181: Wind Armor */ { (s8 *)s_equip_wind_armor, 18, 1, 3, 0, 1500, 0, 0, 0, 0, 0, 0,
        0, 17, -3, 0, 8, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 182: Breidablick */ { (s8 *)s_equip_breidablick, 18, 4, 3, 0, 1500, 0, 0, 0, 0, 0, 0,
        0, 17, 0, 8, 0, -3, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 183: Rune Plate */ { (s8 *)s_equip_rune_plate, 18, 5, 4, 0, 1500, 0, 3, 0, 0, 0, 0,
        0, 18, 0, 0, 0, 0, -4, 10, { 0, 16 }, 0, 0, 0, { 0, 0, 0 } },
    /* 184: Ogre Armor */ { (s8 *)s_equip_ogre_armor, 18, 6, 5, 0, 2250, 10, 251, 0, 0, 0, 0,
        0, 25, 0, 0, 0, 0, 8, -4, { 16, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 185: Armor of Death */ { (s8 *)s_equip_armor_of_death, 18, 6, 4, 0, 1900, 0, 0, 0, 0, 0, 0,
        0, 21, 0, 0, 0, 0, 15, -5, { 0, 64 }, 0, 0, 0, { 0, 0, 0 } },
    /* 186: Southern Cross */ { (s8 *)s_equip_southern_cross, 18, 5, 5, 0, 2500, 0, 0, 0, 0, 0, 0,
        0, 20, 0, 0, 0, 0, -1, 3, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 187: Jeulnelune */ { (s8 *)s_equip_jeulnelune, 18, 1, 4, 0, 1800, 0, 0, 0, 5, 0, 0,
        0, 18, -4, 0, 10, 0, 0, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 188: Diadora's Song */ { (s8 *)s_equip_diadoras_song, 18, 0, 6, 0, 3200, 0, 0, 0, 0, 0, 0,
        0, 26, 0, 0, 0, 0, 0, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 189: Elem Plate */ { (s8 *)s_equip_elem_plate, 18, 5, 0, 0, 2550, 10, 0, 0, 0, 0, 0,
        0, 23, 0, 0, 0, 0, -4, 10, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 190: Torn Cloth */ { (s8 *)s_equip_torn_cloth, 19, 0, 1, 0, 10, 0, 0, 0, 0, 0, 0,
        0, 1, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 191: Robe */ { (s8 *)s_equip_robe, 19, 0, 2, 0, 30, 0, 0, 0, 0, 0, 0,
        0, 2, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 192: Cleric's Vestment */ { (s8 *)s_equip_clerics_vestment, 19, 0, 2, 0, 50, 0, 0, 0, 0, 0, 0,
        0, 2, 0, 0, 0, 0, -1, 5, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 193: Magician's Robe */ { (s8 *)s_equip_magicians_robe, 19, 0, 3, 0, 120, 0, 5, 0, 0, 0, 0,
        0, 3, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 194: Robe of the Wise */ { (s8 *)s_equip_robe_of_the_wise, 19, 0, 3, 0, 300, 0, 8, 0, 0, 0, 0,
        0, 5, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 195: Vestment of Wind */ { (s8 *)s_equip_vestment_of_wind, 19, 1, 4, 0, 400, 0, 5, 0, 0, 0, 0,
        0, 4, -4, 0, 10, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 196: Vestment of Flame */ { (s8 *)s_equip_vestment_of_flame, 19, 2, 4, 0, 400, 0, 5, 0, 0, 0, 0,
        0, 4, 0, -4, 0, 10, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 197: Phoenix Robe */ { (s8 *)s_equip_phoenix_robe, 19, 2, 5, 0, 750, 0, 7, 0, 0, 0, 0,
        0, 5, 0, -5, 0, 15, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 198: Vestment of Earth */ { (s8 *)s_equip_vestment_of_earth, 19, 3, 4, 0, 400, 0, 5, 0, 0, 0, 0,
        0, 4, 10, 0, -4, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 199: Vestment of Water */ { (s8 *)s_equip_vestment_of_water, 19, 4, 4, 0, 400, 0, 5, 0, 0, 0, 0,
        0, 4, 0, 10, 0, -4, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 200: Cloak of Oath */ { (s8 *)s_equip_cloak_of_oath, 19, 5, 4, 0, 750, 0, 7, 0, 0, 0, 5,
        0, 5, 0, 0, 0, 0, -4, 10, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 201: Purified Robe */ { (s8 *)s_equip_purified_robe, 19, 5, 4, 0, 1000, 0, 10, 0, 0, 0, 0,
        0, 6, 0, 0, 0, 0, -5, 15, { 4, 0 }, 0, 0, 2, { 0, 0, 0 } },
    /* 202: Bloodstained Robe */ { (s8 *)s_equip_bloodstained_robe, 19, 6, 4, 0, 1000, 0, 10, 0, 0, 0, 5,
        0, 6, 0, 0, 0, 0, 15, -5, { 4, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 203: Robe of Abyss */ { (s8 *)s_equip_robe_of_abyss, 19, 6, 5, 0, 1750, 0, 8, 0, 0, 0, 2,
        0, 5, 0, 0, 0, 0, 50, -17, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 204: Robe of Devus */ { (s8 *)s_equip_robe_of_devus, 19, 6, 5, 0, 10, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 205: Old Clothing */ { (s8 *)s_equip_old_clothing, 20, 0, 1, 0, 10, 0, 0, 0, 0, 0, 0,
        0, 1, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 206: Plain Clothing */ { (s8 *)s_equip_plain_clothing, 20, 0, 2, 0, 30, 0, 0, 0, 0, 0, 0,
        0, 2, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 207: Witch's Dress */ { (s8 *)s_equip_witchs_dress, 20, 0, 3, 0, 80, 0, 3, 0, 0, 0, 0,
        0, 2, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 208: Fur Coat */ { (s8 *)s_equip_fur_coat, 20, 0, 3, 0, 250, 0, 5, 0, 0, 0, 0,
        0, 4, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 209: Pure-White Dress */ { (s8 *)s_equip_pure_white_dress, 20, 0, 3, 0, 2500, 0, 5, 0, 0, 0, 0,
        0, 3, 0, 0, 0, 0, 2, 5, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 210: Feather Suit */ { (s8 *)s_equip_feather_suit, 20, 1, 4, 0, 400, 0, 7, 0, 0, 0, 0,
        0, 5, -2, 0, 6, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 211: Heat-Tex */ { (s8 *)s_equip_heat_tex, 20, 2, 4, 0, 400, 0, 7, 0, 0, 0, 0,
        0, 5, 0, -2, 0, 6, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 212: Forest Tunic */ { (s8 *)s_equip_forest_tunic, 20, 3, 4, 0, 400, 0, 7, 0, 0, 0, 0,
        0, 5, 6, 0, -2, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 213: Misty Coat */ { (s8 *)s_equip_misty_coat, 20, 4, 4, 0, 400, 0, 7, 0, 0, 0, 0,
        0, 5, 0, 6, 0, -2, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 214: Stardust */ { (s8 *)s_equip_stardust, 20, 5, 4, 0, 1750, 0, 8, 0, 0, 0, 0,
        0, 7, 0, 0, 0, 0, -3, 8, { 1, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 215: Spell Robe */ { (s8 *)s_equip_spell_robe, 20, 6, 4, 0, 1500, 251, 15, 0, 0, 0, 0,
        -2, 8, 0, 0, 0, 0, 8, -3, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 216: Tiny Clothing */ { (s8 *)s_equip_tiny_clothing, 20, 0, 0, 0, 10, 0, 0, 0, 0, 0, 0,
        0, 2, 0, 0, 0, 0, 0, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 217: Count's Garment */ { (s8 *)s_equip_counts_garment, 20, 0, 0, 0, 200, 0, 0, 0, 0, 0, 0,
        0, 3, 0, 0, 0, 0, 0, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 218: Quilted Cloth */ { (s8 *)s_equip_quilted_cloth, 20, 0, 0, 0, 150, 0, 0, 0, 0, 0, 0,
        0, 3, 0, 0, 0, 0, 0, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 219: Royal Garb */ { (s8 *)s_equip_royal_garb, 20, 0, 0, 0, 500, 0, 0, 0, 0, 0, 0,
        0, 4, 0, 0, 0, 0, 0, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 220: Iron Helm */ { (s8 *)s_equip_iron_helm, 21, 0, 1, 0, 30, 0, 0, 0, 0, 0, 0,
        0, 2, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 221: Bone Helm */ { (s8 *)s_equip_bone_helm, 21, 0, 1, 0, 50, 0, 0, 0, 0, 0, 0,
        0, 2, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 222: Armet */ { (s8 *)s_equip_armet, 21, 0, 2, 0, 120, 0, 0, 0, 0, 0, 0,
        0, 4, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 223: Baldr Helm */ { (s8 *)s_equip_baldr_helm, 21, 0, 2, 0, 170, 0, 1, 0, 0, 0, 0,
        0, 5, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 224: Dragon Helm */ { (s8 *)s_equip_dragon_helm, 21, 0, 2, 0, 260, 0, 0, 0, 0, 0, 0,
        0, 4, 0, 4, 0, 0, 0, 0, { 0, 0 }, 0, 0, 1, { 0, 0, 0 } },
    /* 225: Helm of Thunderclap */ { (s8 *)s_equip_helm_of_thunderclap, 21, 1, 3, 0, 410, 0, 0, 0, 0, 0, 0,
        0, 6, -2, 0, 8, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 226: Freude Helm */ { (s8 *)s_equip_freude_helm, 21, 5, 3, 0, 700, 0, 0, 0, 0, 0, 2,
        0, 7, 0, 0, 0, 0, -4, 10, { 0, 4 }, 0, 0, 2, { 0, 0, 0 } },
    /* 227: Ogre Helm */ { (s8 *)s_equip_ogre_helm, 21, 6, 4, 0, 1200, 5, 251, 0, 0, 0, 0,
        -2, 8, 0, 0, 0, 0, 10, -5, { 16, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 228: Helm of the Fearless */ { (s8 *)s_equip_helm_of_the_fearless, 21, 6, 5, 0, 1550, 20, 0, 241, 5, 0, 0,
        0, 6, 0, 0, 0, 0, 3, -1, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 229: Cross Helm */ { (s8 *)s_equip_cross_helm, 21, 0, 0, 0, 150, 0, 0, 0, 0, 0, 0,
        0, 4, 0, 0, 0, 0, 0, 2, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 230: Jelton Helm */ { (s8 *)s_equip_jelton_helm, 21, 5, 0, 0, 2550, 0, 0, 0, 0, 0, 0,
        0, 8, 0, 0, 0, 0, -2, 8, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 231: Leather Hat */ { (s8 *)s_equip_leather_hat, 22, 0, 1, 0, 40, 0, 0, 0, 0, 0, 0,
        0, 2, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 232: Bandanna */ { (s8 *)s_equip_bandanna, 22, 0, 1, 0, 20, 0, 0, 0, 0, 0, 2,
        0, 1, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 233: Hachigane */ { (s8 *)s_equip_hachigane, 22, 0, 1, 0, 40, 0, 0, 0, 0, 0, 0,
        0, 2, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 234: Jin-gasa */ { (s8 *)s_equip_jin_gasa, 22, 0, 1, 0, 50, 0, 0, 0, 1, 0, 0,
        0, 2, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 235: Plumed Headband */ { (s8 *)s_equip_plumed_headband, 22, 0, 1, 0, 60, 0, 0, 0, 0, 0, 0,
        2, 1, 0, 0, 0, 0, -1, 3, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 236: Pointy Hat */ { (s8 *)s_equip_pointy_hat, 22, 0, 1, 0, 100, 0, 4, 0, 0, 0, 0,
        0, 2, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 237: Hannya Mask */ { (s8 *)s_equip_hannya_mask, 22, 0, 2, 0, 180, 0, 0, 2, 0, 0, 2,
        0, 3, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 238: Burning Band */ { (s8 *)s_equip_burning_band, 22, 2, 2, 0, 250, 0, 0, 0, 0, 0, 0,
        0, 3, 0, -2, 0, 5, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 239: Ice Bandanna */ { (s8 *)s_equip_ice_bandanna, 22, 4, 2, 0, 250, 0, 0, 0, 0, 0, 0,
        0, 3, 0, 5, 0, -2, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 240: Celestial Veil */ { (s8 *)s_equip_celestial_veil, 22, 5, 2, 0, 550, 0, 4, 0, 0, 0, 0,
        0, 4, 0, 0, 0, 0, -4, 8, { 64, 0 }, 0, 0, 8, { 0, 0, 0 } },
    /* 241: Red Branch */ { (s8 *)s_equip_red_branch, 22, 1, 3, 0, 950, 0, 0, 0, 10, 0, 0,
        2, 5, -1, 0, 4, 0, 0, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 242: Decoy Cap */ { (s8 *)s_equip_decoy_cap, 22, 0, 3, 0, 300, 0, 0, 0, 0, 0, 0,
        0, 1, 0, 0, 0, 0, 0, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 243: Spellbook */ { (s8 *)s_equip_spellbook, 23, 8, 1, 0, 100, 0, 1, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 244: Book of Wind */ { (s8 *)s_equip_book_of_wind, 23, 1, 2, 0, 200, 0, 4, 0, 0, 0, 0,
        0, 0, -1, 0, 4, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 245: Book of Flame */ { (s8 *)s_equip_book_of_flame, 23, 2, 2, 0, 200, 0, 4, 0, 0, 0, 0,
        0, 0, 0, -1, 0, 4, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 246: Book of Earth */ { (s8 *)s_equip_book_of_earth, 23, 3, 2, 0, 200, 0, 4, 0, 0, 0, 0,
        0, 0, 4, 0, -1, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 247: Book of Water */ { (s8 *)s_equip_book_of_water, 23, 4, 2, 0, 200, 0, 4, 0, 0, 0, 0,
        0, 0, 0, 4, 0, -1, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 248: Book of Bane */ { (s8 *)s_equip_book_of_bane, 23, 6, 2, 0, 300, 0, 5, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 4, -1, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 249: Tempest */ { (s8 *)s_equip_tempest, 23, 7, 3, 0, 50000, 254, 10, 0, 0, 0, 0,
        0, 0, -5, 0, 10, 0, 0, 0, { 4, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 250: Annihilation */ { (s8 *)s_equip_annihilation, 23, 7, 3, 0, 50000, 254, 10, 0, 0, 0, 0,
        0, 0, 0, -5, 0, 10, 0, 0, { 4, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 251: Meteor Strike */ { (s8 *)s_equip_meteor_strike, 23, 7, 3, 0, 50000, 254, 10, 0, 0, 0, 0,
        0, 0, 10, 0, -5, 0, 0, 0, { 4, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 252: White Mute */ { (s8 *)s_equip_white_mute, 23, 7, 3, 0, 50000, 254, 10, 0, 0, 0, 0,
        0, 0, 0, 10, 0, -5, 0, 0, { 4, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 253: Amulet */ { (s8 *)s_equip_amulet, 25, 0, 1, 0, 40, 0, 4, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 254: Ring of Eloquence */ { (s8 *)s_equip_ring_of_eloquence, 25, 0, 2, 0, 250, 246, 10, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 255: Firecrest */ { (s8 *)s_equip_firecrest, 25, 0, 3, 0, 2550, 0, 0, 0, 0, 0, 0,
        5, 20, 20, 20, 20, 20, 20, 20, { 85, 84 }, 0, 0, 0, { 0, 0, 0 } },
    /* 256: Bell of Thunder */ { (s8 *)s_equip_bell_of_thunder, 25, 1, 2, 0, 250, 0, 3, 0, 0, 0, 0,
        0, 0, -3, 0, 8, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 257: Fang of Firedrake */ { (s8 *)s_equip_fang_of_firedrake, 25, 2, 2, 0, 250, 3, 0, 0, 0, 0, 0,
        0, 0, 0, -3, 0, 8, 0, 0, { 0, 0 }, 0, 0, 1, { 0, 0, 0 } },
    /* 258: Naga Ring */ { (s8 *)s_equip_naga_ring, 25, 3, 2, 0, 250, 5, 0, 0, 0, 0, 0,
        0, 0, 8, 0, -3, 0, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 259: Snow Orb */ { (s8 *)s_equip_snow_orb, 25, 4, 2, 0, 250, 0, 5, 0, 0, 0, 0,
        0, 0, 0, 8, 0, -3, 0, 0, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 260: Rosary */ { (s8 *)s_equip_rosary, 25, 5, 1, 0, 50, 0, 3, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 2, { 0, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 261: Elder's Sign */ { (s8 *)s_equip_elders_sign, 25, 5, 2, 0, 600, 0, 6, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, -4, 10, { 0, 0 }, 0, 0, 4, { 0, 0, 0 } },
    /* 262: Feather of Archangel */ { (s8 *)s_equip_feather_of_archangel, 25, 5, 3, 0, 1600, 0, 12, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, -5, 15, { 1, 0 }, 0, 0, 0, { 0, 0, 0 } },
    /* 263: Ring of Branding */ { (s8 *)s_equip_ring_of_branding, 25, 6, 2, 0, 1350, 250, 13, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 8, -6, { 0, 64 }, 0, 0, 0, { 0, 0, 0 } },
    /* 264: Angel's Brooch */ { (s8 *)s_equip_angels_brooch, 25, 5, 2, 0, 2700, 0, 0, 0, 0, 0, 0,
        0, 1, 0, 0, 0, 0, 0, 2, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 265: Rai's Tear */ { (s8 *)s_equip_rais_tear, 25, 0, 2, 0, 3300, 0, 0, 0, 0, 0, 0,
        0, 2, 0, 0, 0, 0, 0, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 266: Runic Cape */ { (s8 *)s_equip_runic_cape, 25, 0, 3, 0, 550, 0, 0, 0, 0, 0, 0,
        0, 3, 5, 5, 5, 5, 0, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 267: Glass Pumpkin */ { (s8 *)s_equip_glass_pumpkin, 25, 0, 0, 0, 170, 0, 0, 0, 0, 0, 0,
        5, 0, 0, 0, 0, 0, 1, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 268: Dream Tiara */ { (s8 *)s_equip_dream_tiara, 25, 5, 0, 0, 1500, 0, 4, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 8, -3, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 269: Royal Crown */ { (s8 *)s_equip_royal_crown, 25, 0, 0, 0, 300, 0, 0, 0, 0, 0, 0,
        0, 1, 0, 0, 0, 0, 0, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 270: Bloody Emblem */ { (s8 *)s_equip_bloody_emblem, 25, 6, 0, 0, 1300, 0, 4, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, -3, 8, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 271: Ring of the Dead */ { (s8 *)s_equip_ring_of_the_dead, 25, 6, 0, 0, 2100, 0, 6, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, -4, 10, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 272: Valiant Mantle */ { (s8 *)s_equip_valiant_mantle, 25, 0, 3, 0, 40, 0, 0, 0, 0, 0, 0,
        0, 3, 0, 0, 0, 0, 0, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 273: Fur-lined Mantle */ { (s8 *)s_equip_fur_lined_mantle, 25, 0, 0, 0, 120, 0, 0, 0, 0, 0, 0,
        0, 1, 0, 0, 0, 0, 0, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 274: Majestic Mantle */ { (s8 *)s_equip_majestic_mantle, 25, 0, 0, 0, 400, 0, 0, 0, 0, 0, 0,
        0, 2, 0, 0, 0, 0, 0, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 275: Blue Sash */ { (s8 *)s_equip_blue_sash, 25, 0, 0, 0, 30, 0, 0, 0, 0, 0, 1,
        0, 1, 0, 0, 0, 0, 0, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 276: Tunic */ { (s8 *)s_equip_tunic, 25, 0, 0, 0, 50, 0, 0, 0, 0, 0, 0,
        0, 3, 0, 0, 0, 0, 0, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
    /* 277: Guard Tunic */ { (s8 *)s_equip_guard_tunic, 25, 0, 0, 0, 80, 0, 0, 0, 0, 0, 0,
        0, 4, 0, 0, 0, 0, 0, 0, { 0, 0 }, 128, 0, 0, { 0, 0, 0 } },
};

/*
 * ItemRecord (0x0C bytes), in initializer order
 *   name, field_04[2], price, field_08[4]
 *
 * field_04[0] is the category. A nonzero field_04[1] excludes the item from squad packs.
 * field_08[0] is the target mode and field_08[1] holds the use flags.
 */
const ItemRecord D_8018E6CC[] = {
    /* 0: None */ { (s8 *)g_resident_names.item_none, { 255, 255 }, 0, { 0, 0, 0, 0 } },
    /* 1: Heal Leaf */ { (s8 *)g_resident_names.item_heal_leaf, { 0, 0 }, 10, { 1, 7, 0, 0 } },
    /* 2: Heal Seed */ { (s8 *)g_resident_names.item_heal_seed, { 0, 0 }, 50, { 1, 7, 0, 0 } },
    /* 3: Heal Pack */ { (s8 *)g_resident_names.item_heal_pack, { 0, 0 }, 120, { 2, 7, 0, 0 } },
    /* 4: Power Fruit */ { (s8 *)g_resident_names.item_power_fruit, { 0, 0 }, 80, { 2, 7, 0, 0 } },
    /* 5: Angel Fruit */ { (s8 *)g_resident_names.item_angel_fruit, { 0, 0 }, 200, { 2, 7, 0, 0 } },
    /* 6: Revive Stone */ { (s8 *)g_resident_names.item_revive_stone, { 0, 0 }, 500, { 1, 7, 0, 0 } },
    /* 7: Altar of Resurrection */ { (s8 *)g_resident_names.item_altar_of_resurrection, { 0, 0 }, 1500, { 1, 7, 0, 0 } },
    /* 8: Quit Gate */ { (s8 *)g_resident_names.item_quit_gate, { 2, 0 }, 150, { 2, 4, 0, 0 } },
    /* 9: Champion Statuette */ { (s8 *)g_resident_names.item_champion_statuette, { 1, 0 }, 2550, { 1, 7, 0, 0 } },
    /* 10: Cup of Life */ { (s8 *)g_resident_names.item_cup_of_life, { 1, 0 }, 2550, { 1, 7, 0, 0 } },
    /* 11: Sword Emblem */ { (s8 *)g_resident_names.item_sword_emblem, { 1, 0 }, 2550, { 1, 7, 0, 0 } },
    /* 12: Bracer of Protection */ { (s8 *)g_resident_names.item_bracer_of_protection, { 1, 0 }, 2550, { 1, 7, 0, 0 } },
    /* 13: Crown of Intellect */ { (s8 *)g_resident_names.item_crown_of_intellect, { 1, 0 }, 2550, { 1, 7, 0, 0 } },
    /* 14: Mirror of Soul */ { (s8 *)g_resident_names.item_mirror_of_soul, { 1, 0 }, 2550, { 1, 7, 0, 0 } },
    /* 15: Stone of Quickness */ { (s8 *)g_resident_names.item_stone_of_quickness, { 1, 0 }, 2550, { 1, 7, 0, 0 } },
    /* 16: Crystal of Precision */ { (s8 *)g_resident_names.item_crystal_of_precision, { 1, 0 }, 2550, { 1, 7, 0, 0 } },
    /* 17: Scroll of Discipline */ { (s8 *)g_resident_names.item_scroll_of_discipline, { 1, 0 }, 2550, { 1, 7, 0, 0 } },
    /* 18: Urn of Chaos */ { (s8 *)g_resident_names.item_urn_of_chaos, { 1, 0 }, 2550, { 1, 7, 0, 0 } },
    /* 19: Goblet of Destiny */ { (s8 *)g_resident_names.item_goblet_of_destiny, { 1, 0 }, 2550, { 1, 7, 0, 0 } },
    /* 20: Flag of Unity */ { (s8 *)g_resident_names.item_flag_of_unity, { 1, 0 }, 2550, { 2, 7, 0, 0 } },
    /* 21: Silver Hourglass */ { (s8 *)g_resident_names.item_silver_hourglass, { 2, 1 }, 300, { 0, 2, 0, 0 } },
    /* 22: Dowsing Rod */ { (s8 *)g_resident_names.item_dowsing_rod, { 2, 1 }, 600, { 0, 2, 0, 0 } },
    /* 23: Love and Peace */ { (s8 *)g_resident_names.item_love_and_peace, { 2, 1 }, 2000, { 3, 2, 0, 0 } },
    /* 24: Medal of Vigor */ { (s8 *)g_resident_names.item_medal_of_vigor, { 3, 0 }, 10, { 0, 0, 0, 0 } },
    /* 25: Ansate Cross */ { (s8 *)g_resident_names.item_ansate_cross, { 3, 0 }, 10, { 0, 0, 0, 0 } },
    /* 26: Marching Baton */ { (s8 *)g_resident_names.item_marching_baton, { 3, 0 }, 10, { 0, 0, 0, 0 } },
    /* 27: Censer of Repose */ { (s8 *)g_resident_names.item_censer_of_repose, { 3, 0 }, 10, { 0, 0, 0, 0 } },
    /* 28: Figurine of Sleipnir */ { (s8 *)g_resident_names.item_figurine_of_sleipnir, { 3, 0 }, 10, { 0, 0, 0, 0 } },
    /* 29: Manual of Warfare */ { (s8 *)g_resident_names.item_manual_of_warfare, { 3, 0 }, 10, { 0, 0, 0, 0 } },
    /* 30: Mastaba's Barrier */ { (s8 *)g_resident_names.item_mastabas_barrier, { 3, 0 }, 10, { 0, 0, 0, 0 } },
    /* 31: Charge Horn */ { (s8 *)g_resident_names.item_charge_horn, { 3, 0 }, 10, { 0, 0, 0, 0 } },
    /* 32: Letter from Father */ { (s8 *)g_resident_names.item_letter_from_father, { 4, 1 }, 10, { 0, 0, 0, 0 } },
    /* 33: Condrite */ { (s8 *)g_resident_names.item_condrite, { 4, 1 }, 450, { 0, 0, 0, 0 } },
    /* 34: Bolt of Silk */ { (s8 *)g_resident_names.item_bolt_of_silk, { 4, 1 }, 2000, { 0, 0, 0, 0 } },
    /* 35: Dragon's Scale */ { (s8 *)g_resident_names.item_dragons_scale, { 4, 1 }, 640, { 0, 0, 0, 0 } },
    /* 36: Dark Invitation */ { (s8 *)g_resident_names.item_dark_invitation, { 4, 1 }, 10, { 0, 0, 0, 0 } },
    /* 37: Package for Gelda */ { (s8 *)g_resident_names.item_package_for_gelda, { 4, 1 }, 10, { 0, 0, 0, 0 } },
    /* 38: Letter from Gelda */ { (s8 *)g_resident_names.item_letter_from_gelda, { 4, 1 }, 10, { 0, 0, 0, 0 } },
    /* 39: Pedra of Wind */ { (s8 *)g_resident_names.item_pedra_of_wind, { 4, 1 }, 10, { 0, 0, 0, 0 } },
    /* 40: Pedra of Flame */ { (s8 *)g_resident_names.item_pedra_of_flame, { 4, 1 }, 10, { 0, 0, 0, 0 } },
    /* 41: Pedra of Earth */ { (s8 *)g_resident_names.item_pedra_of_earth, { 4, 1 }, 10, { 0, 0, 0, 0 } },
    /* 42: Pedra of Water */ { (s8 *)g_resident_names.item_pedra_of_water, { 4, 1 }, 10, { 0, 0, 0, 0 } },
    /* 43: Pedra of Virtue */ { (s8 *)g_resident_names.item_pedra_of_virtue, { 4, 1 }, 10, { 0, 0, 0, 0 } },
    /* 44: Pedra of Bane */ { (s8 *)g_resident_names.item_pedra_of_bane, { 4, 1 }, 10, { 0, 0, 0, 0 } },
};
static const u32 s_padding_8018E8E8[2] = { 0 };

/* Fixed character names. The class-indexed view starts 81 pointers early. */
static const char s_name_magnus[8] = "Magnus";
static const char s_name_dio[4] = "Dio";
static const char s_name_leia[8] = "Leia";
static const char s_name_destin[8] = "Destin";
static const char s_name_debonair[12] = "Debonair";
static const char s_name_gilbert[8] = "Gilbert";
static const char s_name_aisha[8] = "Aisha";
static const char s_name_saradin[8] = "Saradin";
static const char s_name_vad[4] = "Vad";
static const char s_name_europea[8] = "Europea";
static const char s_name_biske[8] = "Biske";
static const char s_name_ankiseth[12] = "Ankiseth";
static const char s_name_yumil[8] = "Yumil";
static const char s_name_amrius[8] = "Amrius";
static const char s_name_procus[8] = "Procus";
static const char s_name_richard[8] = "Richard";
static const char s_name_baldwin[8] = "Baldwin";
static const char s_name_thamuz[8] = "Thamuz";
static const char s_name_pruflas[8] = "Pruflas";
static const char s_name_amazeroth[12] = "Amazeroth";
static const char s_name_vapula[8] = "Vapula";
static const char s_name_godeslas[12] = "Godeslas";
static const char s_name_kerikov[8] = "Kerikov";
static const char s_name_silvis[8] = "Silvis";
static const char s_name_xevec[8] = "Xevec";
static const char s_name_rhade[8] = "Rhade";
static const char s_name_knight_of_danika[20] = "Knight of Danika";
static const char s_name_troi[8] = "Troi";
static const char s_name_asnabel[8] = "Asnabel";
static const char s_name_katreda[8] = "Katreda";
static const char s_name_liedel[8] = "Liedel";
static const char s_name_sheen[8] = "Sheen";
static const char s_name_meredia[8] = "Meredia";
static const char s_name_paul[8] = "Paul";
static const char s_name_carth[8] = "Carth";
static const char s_name_hugo[8] = "Hugo";
static const char s_name_frederick[12] = "Frederick";
static const char s_name_odiron[8] = "Odiron";
static const char s_name_mari[8] = "Mari";
static const char s_name_zeda[8] = "Zeda";
static const char s_name_danika[8] = "Danika";
static const char s_name_lurud[8] = "Lurud";
static const char s_name_stabilo[8] = "Stabilo";
static const char s_name_qad[4] = "Qad";
static const char s_name_efeminette[12] = "Efeminette";
static const char s_name_zhontac[8] = "Zhontac";
static const char s_name_valna[8] = "Valna";
static const char s_name_makisi[8] = "Makisi";
static const char s_name_ariosh[8] = "Ariosh";
static const char s_name_nagate[8] = "Nagate";
static const char s_name_tuzt[8] = "Tuzt";
static const char s_name_robert[8] = "Robert";
static const char s_name_giolse[8] = "Giolse";
static const char s_name_ujeanne[8] = "Ujeanne";
static const char s_name_jeal[8] = "Jeal";
static const char s_name_fourierre[12] = "Fourierre";
static const char s_name_eudika[8] = "Eudika";
static const char s_name_dekarabia[12] = "Dekarabia";
static const char s_name_kageiye[8] = "Kageiye";
static const char s_name_rugale[8] = "Rugale";
static const char s_name_diomedes[12] = "Diomedes";
static const char s_name_mylmurre[12] = "Mylmurre";
static const char s_name_reucharle[12] = "Reucharle";
static const char s_name_frohm[8] = "Frohm";
static const char s_name_vesalus[8] = "Vesalus";
static const char s_name_ruolanair[12] = "Ruolanair";
static const char s_name_deneb[8] = "Deneb";
static const char s_name_grozz_nuy[12] = "Grozz Nuy";

static const u8 *const s_unique_names[] = {
    (const u8 *)s_name_magnus, (const u8 *)s_name_magnus,
    (const u8 *)s_name_magnus, (const u8 *)s_name_dio,
    (const u8 *)s_name_dio, (const u8 *)s_name_leia,
    (const u8 *)s_name_leia, (const u8 *)s_name_destin,
    (const u8 *)s_name_debonair, (const u8 *)s_name_gilbert,
    (const u8 *)s_name_aisha, (const u8 *)s_name_saradin,
    (const u8 *)s_name_vad, (const u8 *)s_name_europea,
    (const u8 *)s_name_biske, (const u8 *)s_name_biske,
    (const u8 *)s_name_ankiseth, (const u8 *)s_name_yumil,
    (const u8 *)s_name_amrius, (const u8 *)s_name_amrius,
    (const u8 *)s_name_procus, (const u8 *)s_name_richard,
    (const u8 *)s_name_baldwin, (const u8 *)s_name_thamuz,
    (const u8 *)s_name_pruflas, (const u8 *)s_name_amazeroth,
    (const u8 *)s_name_vapula, (const u8 *)s_name_godeslas,
    (const u8 *)s_name_kerikov, (const u8 *)s_name_silvis,
    (const u8 *)s_name_xevec, (const u8 *)s_name_rhade,
    (const u8 *)s_name_knight_of_danika, (const u8 *)g_resident_names.dash_item_end,
    (const u8 *)g_resident_names.dash_item_end, (const u8 *)g_resident_names.dash_item_end,
    (const u8 *)s_name_troi, (const u8 *)s_name_asnabel,
    (const u8 *)s_name_katreda, (const u8 *)s_name_liedel,
    (const u8 *)s_name_sheen, (const u8 *)s_name_meredia,
    (const u8 *)s_name_paul, (const u8 *)s_name_carth,
    (const u8 *)s_name_hugo, (const u8 *)s_name_frederick,
    (const u8 *)s_name_odiron, (const u8 *)s_name_mari,
    (const u8 *)s_name_zeda, (const u8 *)g_resident_names.dash_item_end,
    (const u8 *)g_resident_names.dash_item_end, (const u8 *)g_resident_names.dash_item_end,
    (const u8 *)g_resident_names.dash_item_end, (const u8 *)s_name_danika,
    (const u8 *)s_name_danika, (const u8 *)s_name_danika,
    (const u8 *)s_name_lurud, (const u8 *)s_name_stabilo,
    (const u8 *)s_name_qad, (const u8 *)s_name_efeminette,
    (const u8 *)s_name_zhontac, (const u8 *)s_name_valna,
    (const u8 *)s_name_makisi, (const u8 *)s_name_ariosh,
    (const u8 *)s_name_nagate, (const u8 *)s_name_tuzt,
    (const u8 *)s_name_robert, (const u8 *)s_name_giolse,
    (const u8 *)s_name_ujeanne, (const u8 *)s_name_jeal,
    (const u8 *)s_name_fourierre, (const u8 *)s_name_eudika,
    (const u8 *)s_name_dekarabia, (const u8 *)s_name_kageiye,
    (const u8 *)s_name_rugale, (const u8 *)s_name_diomedes,
    (const u8 *)s_name_mylmurre, (const u8 *)s_name_reucharle,
    (const u8 *)s_name_frohm, (const u8 *)s_name_vesalus,
    (const u8 *)s_name_danika, (const u8 *)s_name_ruolanair,
    (const u8 *)s_name_deneb, (const u8 *)s_name_grozz_nuy,
    (const u8 *)g_resident_names.dash_item_end, (const u8 *)g_resident_names.dash_item_end,
    (const u8 *)g_resident_names.dash_item_end, (const u8 *)g_resident_names.dash_item_end,
    (const u8 *)g_resident_names.dash_item_end, (const u8 *)g_resident_names.dash_item_end,
    (const u8 *)g_resident_names.dash_item_end, (const u8 *)g_resident_names.dash_item_end,
    (const u8 *)g_resident_names.dash_item_end, (const u8 *)g_resident_names.dash_item_end,
    (const u8 *)g_resident_names.dash_item_end, (const u8 *)g_resident_names.dash_item_end,
    (const u8 *)g_resident_names.dash_item_end, (const u8 *)g_resident_names.dash_item_end,
    (const u8 *)g_resident_names.dash_item_end, (const u8 *)g_resident_names.dash_item_end,
    (const u8 *)g_resident_names.dash_item_end, (const u8 *)g_resident_names.dash_item_end,
    (const u8 *)s_name_odiron,
};
