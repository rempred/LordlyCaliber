/*
 * Class data for army organization, character creation and battle calculations.
 *
 * Each query reads a 0x48 byte row in g_class_records. Take the low byte of
 * each class ID. Use the primary row when its related_class_id at +0x45 equals the
 * secondary ID, otherwise use the secondary row. The standalone middle attack ID always
 * comes from the secondary row. None of these queries changes the character or the table.
 *
 * For a class edit, change +0x47 for item capacity, +0x36 for slot locks or +0x3D through
 * +0x40 for battle power. To adjust level gains, edit the growth bytes on the secondary
 * row. character_apply_level_up reads that row directly, even when these paired queries
 * choose the primary. For attack inheritance, see class_get_row_attack_id and
 * class_get_row_attack_count.
 */

#include "game/character_record.h"
#include "game/class_field_lookups.h"
#include "game/equipment_data.h"
#include "game/resident_names.h"

/*
 * Masking narrows each argument without checking table bounds. A secondary ID of zero
 * still participates in the comparison.
 */
/* Keep separate returns so KMC can load each field in the branch that selects it. */
#define RETURN_CLASS_FIELD(primary_id, secondary_id, field) \
    int primary = (primary_id) & 0xFF; \
    int alternate = (secondary_id) & 0xFF; \
    if (g_class_records[primary].related_class_id == alternate) { \
        return g_class_records[primary].field; \
    } \
    return g_class_records[alternate].field

/* === Squad inventory and class traits === */

/*
 * Return one member's item capacity at +0x47. Army organization sums these contributions
 * across occupied formation positions before trimming the ten item slots.
 */
u8 class_get_item_capacity(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, item_capacity);
}

/* Return the element at +0x46. Character initialization rolls 1 to 4 for 0xFF. */
u8 class_get_element(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, element);
}

/* Return the complete slot lock mask at +0x36 for the selected class pair. */
u8 class_get_equipment_slot_lock_mask(int primary_class_id, int secondary_class_id)
{
    /*
     * Menu slots 1 to 4 test bits 0x01, 0x02, 0x04 and 0x08. A set bit blocks changing
     * that slot. A clear bit still leaves the equipment presence check.
     */
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, field_36);
}

/* === Battle power coefficients === */

/* Return the +0x3D base shared by physical and dexterity attack power. */
u8 class_get_physical_attack_coefficient(int primary_class_id, int secondary_class_id)
{
    /* Battle adds weapon strength or summed dexterity bonuses before dividing by 6.0. */
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, field_3D[0]);
}

/* Return the +0x3E base. Magic power starts at (base + gear intelligence) / 6.0. */
u8 class_get_magic_attack_coefficient(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, field_3D[1]);
}

/* Return the target's +0x3F physical defense base, scaled by 1/20 in battle. */
u8 class_get_physical_defense_coefficient(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, field_3D[2]);
}

/* Return the target's +0x40 magic defense base, scaled by 1/20 in battle. */
u8 class_get_magic_defense_coefficient(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, field_3D[3]);
}

/* === Base stats and growth === */

/* Return the starting maximum HP halfword at +0x08. */
u16 class_get_base_max_hp(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, base_max_hp);
}

/* Return the +0x0A HP growth byte before rolls and equipment bonuses. */
u8 class_get_max_hp_growth(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, max_hp_growth);
}

/* Return starting strength at +0x0C, before any growth steps. */
u16 class_get_base_strength(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, base_strength);
}

/* Return the +0x0E strength gain before the roll and the shared HP gear bonus. */
u8 class_get_strength_growth(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, strength_growth);
}

/* Return starting vitality from the halfword at +0x10. */
u16 class_get_base_vitality(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, base_vitality);
}

/* Return the class contribution to vitality growth at +0x12. */
u8 class_get_vitality_growth(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, vitality_growth);
}

/* Return starting intelligence from the halfword at +0x14. */
u16 class_get_base_intelligence(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, base_intelligence);
}

/* Return the intelligence growth byte at +0x16 before other bonuses. */
u8 class_get_intelligence_growth(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, intelligence_growth);
}

/* Return starting mentality from the halfword at +0x18. */
u16 class_get_base_mentality(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, base_mentality);
}

/* Return the mentality gain at +0x1A before rolls and gear. */
u8 class_get_mentality_growth(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, mentality_growth);
}

/* Return starting agility from the halfword at +0x1C. */
u16 class_get_base_agility(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, base_agility);
}

/* Return the class contribution to agility growth at +0x1E. */
u8 class_get_agility_growth(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, agility_growth);
}

/* Return starting dexterity from the halfword at +0x20. */
u16 class_get_base_dexterity(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, base_dexterity);
}

/* Return dexterity growth at +0x22, the last of the seven growth bytes. */
u8 class_get_dexterity_growth(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, dexterity_growth);
}

/* Return base luck at +0x23. Initialization writes it after replaying levels. */
u8 class_get_base_luck(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, base_luck);
}

/* Return base alignment at +0x24 for the original class pair at initialization. */
u8 class_get_base_alignment(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, base_alignment);
}

/* === Resistances and movement === */

/* Return physical resistance at +0x25 for element 0. */
u8 class_get_physical_resistance(int primary_class_id, int secondary_class_id)
{
    /*
     * battle_compute_attack_amount adds signed gear bonuses before clamping resistance to
     * 0 through 100. Its elemental cases also add an affinity adjustment.
     */
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, physical_resistance);
}

/* Return air resistance at +0x26 for elements 1, 9 and 13. */
u8 class_get_air_resistance(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, air_resistance);
}

/* Return fire resistance at +0x27 for elements 2, 10 and 14. */
u8 class_get_fire_resistance(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, fire_resistance);
}

/* Return earth resistance at +0x28 for elements 3 and 11. */
u8 class_get_earth_resistance(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, earth_resistance);
}

/* Return water resistance at +0x29 for elements 4 and 12. */
u8 class_get_water_resistance(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, water_resistance);
}

/* Return virtue resistance at +0x2A for element 5, before alignment scaling. */
u8 class_get_virtue_resistance(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, virtue_resistance);
}

/* Return bane resistance at +0x2B for element 6, before alignment scaling. */
u8 class_get_bane_resistance(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, bane_resistance);
}

/*
 * Return the movement code at +0x2C. Battle terrain indexing uses (code - 1) % 7 in
 * unsigned arithmetic.
 */
u8 class_get_movement_type(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, movement_type);
}

/* === Raw formation attacks and unit size === */

/* Return the front attack ID at +0x37. These direct queries pass 0xFF through. */
u8 class_get_front_row_attack_id(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, front_row_attack_id);
}

/* Return the selected class's front attack count at +0x38, independent of its ID. */
u8 class_get_front_row_attack_count(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, front_row_attack_count);
}

/*
 * Return the secondary class's middle attack ID at +0x39. A related primary can supply the
 * middle count even when its own middle ID differs.
 */
u8 class_get_middle_row_attack_id(int primary_class_id, int secondary_class_id)
{
    int alternate_class;
    int entry_offset;
    u8 related_class;

    related_class = g_class_records[primary_class_id & 0xFF].related_class_id;
    alternate_class = secondary_class_id & 0xFF;
    if (related_class != alternate_class) {
        entry_offset = alternate_class * sizeof(CharacterClassRecord);
    } else {
        /* Here related_class equals alternate_class, so both paths reach the same row. */
        entry_offset = related_class * sizeof(CharacterClassRecord);
    }

    return ((CharacterClassRecord *)((u8 *)g_class_records + entry_offset))->middle_row_attack_id;
}

/* Return the middle attack count at +0x3A using the usual class pair test. */
u8 class_get_middle_row_attack_count(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, middle_row_attack_count);
}

/* Return the selected class's rear attack ID at +0x3B without substitution. */
u8 class_get_rear_row_attack_id(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, rear_row_attack_id);
}

/* Return the raw rear attack count at +0x3C, including a possible 0xFF. */
u8 class_get_rear_row_attack_count(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, rear_row_attack_count);
}

/*
 * Return size at +0x04. Formation moves charge two places for size 2 and one otherwise. In
 * func_002190AC, opponent size 0 scales its XP share by 0.8 and size 2 by 1.5.
 */
u8 class_get_unit_size(int primary_class_id, int secondary_class_id)
{
    RETURN_CLASS_FIELD(primary_class_id, secondary_class_id, unit_size);
}

/* Element and attack names start on word boundaries. */
/* OB64 text uses \016 (0x0E) to start the narrow font and \017 (0x0F) to end it.
 * The sequence \020c (0x10 followed by c) inserts a narrow space. */
static const char s_element_physical[12] = "Physical";
static const char s_element_wind[8] = "Wind";
static const char s_element_flame[8] = "Flame";
static const char s_element_earth[8] = "Earth";
static const char s_element_water[8] = "Water";
static const char s_element_virtue[8] = "Virtue";
static const char s_element_bane[8] = "Bane";
static const char s_element_drakonite[12] = "Drakonite";
static const char s_element_variable[12] = "Variable";
static const char s_element_wind_plus_flame[12] = "Wind+Flame";
static const char s_element_flame_plus_wind[12] = "Flame+Wind";
static const char s_element_earth_plus_flame[12] = "Earth+Flame";
static const char s_element_water_plus_earth[12] = "Water+Earth";
static const char s_element_wind_plus_bane[12] = "Wind+Bane";
static const char s_element_flame_plus_bane[12] = "Flame+Bane";

static const char s_atk_thrust[8] = "Thrust";
static const char s_atk_peck[8] = "Peck";
static const char s_atk_pierce[8] = "Pierce";
static const char s_atk_slash[8] = "Slash";
static const char s_atk_cleave[8] = "Cleave";
static const char s_atk_rend[8] = "Rend";
static const char s_atk_claw[8] = "Claw";
static const char s_atk_bite[8] = "Bite";
static const char s_atk_strike[8] = "Strike";
static const char s_atk_crush[8] = "Crush";
static const char s_atk_smash[8] = "Smash";
static const char s_atk_lash[8] = "Lash";
static const char s_atk_pull_strings[16] = "Pull Strings";
static const char s_atk_shoot[8] = "Shoot";
static const char s_atk_take_a_peek[12] = "Take a Peek";
static const char s_atk_flip_over[12] = "Flip Over";
static const char s_atk_sonic_boom[12] = "Sonic Boom";
static const char s_atk_wind_shot[12] = "Wind Shot";
static const char s_atk_thunder_arrow[20] = "\016Thunder\020cArrow\017";
static const char s_atk_wind_storm[12] = "Wind Storm";
static const char s_atk_mesmerize[12] = "Mesmerize";
static const char s_atk_life_drain[12] = "Life Drain";
static const char s_atk_throw_a_kiss[16] = "Throw a Kiss";
static const char s_atk_gaze_of_terror[20] = "\016Gaze of\020cTerror\017";
static const char s_atk_pumpkin_smash[16] = "Pumpkin Smash";
static const char s_atk_pumpkin_shower[20] = "\016Pumpkin\020cShower\017";
static const char s_atk_banish[8] = "Banish";
static const char s_atk_jihad[8] = "Jihad";
static const char s_atk_magic_missile[16] = "Magic Missile";
static const char s_atk_abyss[8] = "Abyss";
static const char s_atk_lightning_breath[20] = "\016Lightning\020cBreath\017";
static const char s_atk_fire_breath[12] = "Fire Breath";
static const char s_atk_acid_breath[12] = "Acid Breath";
static const char s_atk_breath_of_cold[16] = "Breath of Cold";
static const char s_atk_sacred_breath[16] = "Sacred Breath";
static const char s_atk_rotten_breath[16] = "Rotten Breath";
static const char s_atk_petrify[8] = "Petrify";
static const char s_atk_radiant_gale[16] = "Radiant Gale";
static const char s_atk_crimson_note[16] = "Crimson Note";
static const char s_atk_earthquake[12] = "Earthquake";
static const char s_atk_clear_disaster[20] = "\016Clear\020cDisaster\017";
static const char s_atk_divine_ray[12] = "Divine Ray";
static const char s_atk_evil_dead[12] = "Evil Dead";
static const char s_atk_evocation[12] = "Evocation";
static const char s_atk_ninja_art[12] = "Ninja Art";
static const char s_atk_lightning[12] = "Lightning";
static const char s_atk_thunder_flare[16] = "Thunder Flare";
static const char s_atk_shock_bolt[12] = "Shock Bolt";
static const char s_atk_thunderbird[12] = "Thunderbird";
static const char s_atk_fireball[12] = "Fireball";
static const char s_atk_fire_storm[12] = "Fire Storm";
static const char s_atk_ray_of_paralysis[20] = "\016Ray of\020cParalysis\017";
static const char s_atk_salamander[12] = "Salamander";
static const char s_atk_acid_vapor[12] = "Acid Vapor";
static const char s_atk_crag_press[12] = "Crag Press";
static const char s_atk_poison_cloud[16] = "Poison Cloud";
static const char s_atk_gnome[8] = "Gnome";
static const char s_atk_ice_blast[12] = "Ice Blast";
static const char s_atk_ice_field[12] = "Ice Field";
static const char s_atk_slumber_mist[16] = "Slumber Mist";
static const char s_atk_fenrir[8] = "Fenrir";
static const char s_atk_healing[8] = "Healing";
static const char s_atk_healing_plus[16] = "Healing Plus";
static const char s_atk_word_of_pain[16] = "Word of Pain";
static const char s_atk_dark_quest[12] = "Dark Quest";
static const char s_atk_nightmare[12] = "Nightmare";
static const char s_atk_dark_lore[12] = "Dark Lore";
static const char s_atk_tempest[8] = "Tempest";
static const char s_atk_annihilation[16] = "Annihilation";
static const char s_atk_meteor_strike[16] = "Meteor Strike";
static const char s_atk_white_mute[12] = "White Mute";
static const char s_atk_ionosphere[12] = "Ionosphere";
static const char s_atk_atmosphere[12] = "Atmosphere";
static const char s_atk_deep_sleep[12] = "Deep Sleep";
static const char s_atk_plasma_ball[12] = "Plasma Ball";
static const char s_atk_plasma_storm[16] = "Plasma Storm";
static const char s_atk_bind_flare[12] = "Bind Flare";
static const char s_atk_lava_shot[12] = "Lava Shot";
static const char s_atk_lava_flow[12] = "Lava Flow";
static const char s_atk_poison_plant[16] = "Poison Plant";
static const char s_atk_clay_assault[16] = "Clay Assault";
static const char s_atk_blue_spiral[12] = "Blue Spiral";
static const char s_atk_poison_lime[12] = "Poison Lime";
static const char s_atk_infest[8] = "Infest";
static const char s_atk_inferno[8] = "Inferno";
static const char s_atk_black_breeze[16] = "Black Breeze";
static const char s_atk_dark_blaze[12] = "Dark Blaze";
static const char s_atk_dark_flame[12] = "Dark Flame";
static const char s_atk_doom[8] = "Doom";
static const char s_atk_sonic_blast[12] = "Sonic Blast";
static const char s_atk_wind_blast[12] = "Wind Blast";
static const char s_atk_fire_blast[12] = "Fire Blast";
static const char s_atk_earth_blast[12] = "Earth Blast";
static const char s_atk_aqua_blast[12] = "Aqua Blast";
static const char s_atk_holy_blast[12] = "Holy Blast";
static const char s_atk_dark_blast[12] = "Dark Blast";
static const char s_atk_sonic_blade[12] = "Sonic Blade";
static const char s_atk_ignis_fatuus[16] = "Ignis Fatuus";
static const char s_atk_mirage_slash[16] = "Mirage Slash";
static const char s_atk_fatal_dance[12] = "Fatal Dance";

s8 *D_80187BD4[] = {
    (s8 *)s_element_physical, (s8 *)s_element_wind,
    (s8 *)s_element_flame, (s8 *)s_element_earth,
    (s8 *)s_element_water, (s8 *)s_element_virtue,
    (s8 *)s_element_bane, (s8 *)s_element_drakonite,
    (s8 *)s_element_variable, (s8 *)s_element_wind_plus_flame,
    (s8 *)s_element_flame_plus_wind, (s8 *)s_element_earth_plus_flame,
    (s8 *)s_element_water_plus_earth, (s8 *)s_element_wind_plus_bane,
    (s8 *)s_element_flame_plus_bane, (s8 *)g_resident_names.blank_empty,
};

/*
 * CharacterClassRecord (0x48 bytes), in initializer order
 *   name_ptr, unit_size, body_code, leadership, field_07,
 *   base_max_hp, max_hp_growth, field_0B,
 *   base_strength, strength_growth, field_0F,
 *   base_vitality, vitality_growth, field_13,
 *   base_intelligence, intelligence_growth, field_17,
 *   base_mentality, mentality_growth, field_1B,
 *   base_agility, agility_growth, field_1F,
 *   base_dexterity, dexterity_growth, base_luck,
 *   base_alignment, physical_resistance, air_resistance, fire_resistance,
 *   earth_resistance, water_resistance, virtue_resistance, bane_resistance,
 *   movement_type, field_2D, default_equipment_slot_0, default_equipment_slot_1,
 *   default_equipment_slot_2, default_equipment_slot_3, field_36 (slot lock mask),
 *   front_row_attack_id, front_row_attack_count, middle_row_attack_id,
 *   middle_row_attack_count, rear_row_attack_id, rear_row_attack_count,
 *   field_3D { physical attack, magic attack, physical defense, magic defense },
 *   first_history_class_id, first_history_level_cutoff, second_history_class_id,
 *   second_history_level_cutoff, related_class_id, element, item_capacity
 *
 * The four values in field_3D are power coefficients. The first name pointer
 * is the final word of the preceding physical row. Scenario setup writes
 * through the class table at D_8018A9F2.
 */
CharacterClassRecord g_class_records[] = {
    /* 0: None */ {
        (const u8 *)g_resident_names.class_none, 255, 255, 255, 0,
        65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 255,
        255, 255, 255, 255, 255, 255, 255, 255, 255, 0, 65535, 65535, 65535, 65535,
        255, 255, 255, 255, 255, 255, 255, { 255, 255, 255, 255 }, 255, 255, 255, 255, 255, 255, 255
    },
    /* 1: Soldier */ {
        (const u8 *)g_resident_names.class_soldier, 0, 3, 0, 0,
        75, 3, 0, 50, 2, 0, 50, 2, 0, 50, 1, 0, 50, 2, 0, 50, 2, 0, 50, 2, 50,
        50, 50, 50, 50, 50, 50, 50, 50, 2, 0, 73, 153, 0, 0,
        3, 1, 1, 1, 1, 1, 1, { 40, 28, 40, 40 }, 0, 0, 0, 0, 0, 0, 1
    },
    /* 2: Fighter */ {
        (const u8 *)g_resident_names.class_fighter, 1, 0, 0, 0,
        70, 4, 0, 50, 3, 0, 50, 2, 0, 40, 2, 0, 46, 2, 0, 42, 1, 0, 45, 2, 50,
        50, 45, 50, 50, 50, 50, 50, 50, 2, 0, 1, 159, 135, 220,
        0, 4, 2, 4, 1, 4, 1, { 50, 28, 20, 22 }, 0, 0, 0, 0, 0, 255, 2
    },
    /* 3: Lycanthrope */ {
        (const u8 *)g_resident_names.class_lycanthrope, 1, 0, 0, 0,
        65, 5, 0, 50, 4, 0, 50, 2, 0, 50, 2, 0, 50, 2, 0, 50, 2, 0, 50, 2, 50,
        50, 50, 50, 50, 50, 50, 50, 50, 2, 0, 2, 168, 142, 222,
        15, 4, 2, 4, 1, 4, 1, { 50, 28, 20, 22 }, 0, 0, 0, 0, 0, 255, 2
    },
    /* 4: Amazon */ {
        (const u8 *)g_resident_names.class_amazon, 1, 1, 0, 0,
        65, 3, 0, 50, 3, 0, 45, 1, 0, 45, 2, 0, 48, 2, 0, 50, 2, 0, 52, 2, 50,
        50, 48, 50, 50, 50, 50, 50, 50, 3, 0, 102, 155, 0, 232,
        0, 14, 1, 14, 1, 14, 2, { 48, 28, 20, 23 }, 0, 0, 0, 0, 0, 255, 2
    },
    /* 5: Knight */ {
        (const u8 *)g_resident_names.class_knight, 1, 0, 1, 0,
        95, 4, 0, 70, 4, 0, 65, 3, 0, 55, 2, 0, 61, 3, 0, 52, 3, 0, 60, 2, 50,
        58, 42, 50, 50, 50, 50, 53, 46, 2, 0, 2, 177, 142, 222,
        0, 4, 2, 4, 1, 4, 1, { 55, 31, 25, 24 }, 2, 6, 0, 0, 0, 255, 2
    },
    /* 6: Berserker */ {
        (const u8 *)g_resident_names.class_berserker, 1, 0, 1, 0,
        95, 4, 0, 70, 4, 0, 65, 4, 0, 55, 2, 0, 61, 3, 0, 52, 3, 0, 60, 2, 48,
        40, 53, 50, 48, 51, 50, 50, 50, 2, 0, 48, 155, 0, 220,
        0, 9, 2, 9, 1, 9, 1, { 58, 29, 28, 23 }, 2, 6, 0, 0, 0, 255, 2
    },
    /* 7: Fencer */ {
        (const u8 *)g_resident_names.class_fencer, 1, 0, 1, 0,
        95, 3, 0, 70, 4, 0, 65, 2, 0, 55, 2, 0, 61, 4, 0, 52, 4, 0, 60, 4, 50,
        50, 50, 50, 50, 50, 50, 50, 50, 2, 0, 22, 154, 0, 234,
        0, 4, 2, 4, 1, 4, 1, { 54, 37, 20, 24 }, 2, 6, 0, 0, 0, 255, 2
    },
    /* 8: Phalanx */ {
        (const u8 *)g_resident_names.class_phalanx, 1, 0, 1, 0,
        100, 4, 0, 74, 3, 0, 68, 4, 0, 58, 2, 0, 64, 3, 0, 54, 2, 0, 63, 2, 50,
        50, 47, 50, 50, 50, 50, 50, 50, 2, 0, 74, 168, 144, 220,
        0, 3, 2, 3, 1, 3, 1, { 50, 34, 30, 22 }, 2, 7, 0, 0, 0, 255, 2
    },
    /* 9: Beast Tamer */ {
        (const u8 *)g_resident_names.class_beast_tamer, 1, 0, 1, 0,
        95, 4, 0, 70, 4, 0, 65, 3, 0, 55, 2, 0, 61, 2, 0, 52, 3, 0, 60, 3, 50,
        40, 52, 50, 50, 50, 50, 50, 50, 4, 0, 88, 155, 0, 0,
        0, 12, 2, 12, 2, 12, 1, { 54, 29, 22, 20 }, 2, 6, 0, 0, 0, 255, 2
    },
    /* 10: Doll Master */ {
        (const u8 *)g_resident_names.class_doll_master, 1, 0, 1, 0,
        100, 3, 0, 74, 3, 0, 68, 3, 0, 58, 4, 0, 64, 3, 0, 54, 3, 0, 63, 4, 50,
        50, 50, 50, 50, 50, 50, 50, 50, 2, 0, 127, 191, 253, 232,
        0, 13, 2, 13, 2, 13, 1, { 48, 48, 21, 26 }, 2, 7, 0, 0, 0, 255, 1
    },
    /* 11: Ninja */ {
        (const u8 *)g_resident_names.class_ninja, 1, 0, 0, 0,
        90, 3, 0, 66, 4, 0, 62, 2, 0, 52, 3, 0, 58, 3, 0, 50, 5, 0, 57, 3, 50,
        35, 50, 50, 50, 50, 50, 50, 50, 3, 0, 94, 157, 0, 233,
        0, 6, 2, 6, 1, 6, 1, { 46, 46, 20, 23 }, 2, 5, 0, 0, 0, 255, 1
    },
    /* 12: Wizard */ {
        (const u8 *)g_resident_names.class_wizard, 1, 0, 1, 0,
        95, 2, 0, 70, 2, 0, 65, 2, 0, 55, 5, 0, 61, 3, 0, 52, 2, 0, 60, 2, 50,
        30, 50, 52, 52, 52, 52, 52, 52, 2, 0, 117, 191, 243, 253,
        0, 45, 1, 45, 1, 45, 2, { 35, 53, 18, 30 }, 2, 6, 0, 0, 0, 255, 1
    },
    /* 13: Archer */ {
        (const u8 *)g_resident_names.class_archer, 1, 1, 1, 0,
        85, 3, 0, 70, 3, 0, 55, 3, 0, 60, 2, 0, 63, 3, 0, 65, 3, 0, 67, 4, 50,
        48, 50, 50, 50, 50, 50, 50, 50, 3, 0, 103, 155, 0, 231,
        0, 14, 1, 14, 2, 14, 2, { 52, 38, 22, 22 }, 4, 6, 0, 0, 0, 255, 2
    },
    /* 14: Dragon Tamer */ {
        (const u8 *)g_resident_names.class_dragon_tamer, 1, 1, 1, 0,
        85, 4, 0, 70, 4, 0, 55, 4, 0, 60, 3, 0, 63, 3, 0, 65, 2, 0, 67, 3, 50,
        54, 51, 50, 50, 50, 50, 50, 50, 2, 0, 40, 159, 0, 221,
        0, 1, 2, 1, 1, 1, 1, { 50, 39, 24, 24 }, 4, 6, 0, 0, 0, 255, 2
    },
    /* 15: Valkyrie */ {
        (const u8 *)g_resident_names.class_valkyrie, 1, 1, 1, 0,
        85, 3, 0, 70, 3, 0, 55, 3, 0, 60, 3, 0, 63, 3, 0, 65, 3, 0, 67, 3, 50,
        58, 46, 60, 50, 50, 50, 55, 48, 5, 0, 74, 167, 135, 235,
        0, 5, 2, 5, 1, 51, 2, { 48, 49, 22, 26 }, 4, 6, 0, 0, 0, 255, 2
    },
    /* 16: Witch */ {
        (const u8 *)g_resident_names.class_witch, 1, 1, 1, 0,
        89, 3, 0, 74, 2, 0, 57, 2, 0, 63, 5, 0, 66, 4, 0, 68, 3, 0, 70, 3, 58,
        45, 50, 54, 54, 54, 54, 54, 54, 2, 0, 117, 207, 243, 236,
        0, 47, 1, 47, 1, 47, 2, { 36, 51, 18, 31 }, 4, 7, 0, 0, 0, 255, 1
    },
    /* 17: Sorceress */ {
        (const u8 *)g_resident_names.class_sorceress, 1, 1, 1, 0,
        85, 2, 0, 70, 2, 0, 55, 2, 0, 60, 4, 0, 63, 4, 0, 65, 2, 0, 67, 2, 50,
        35, 50, 52, 52, 52, 52, 52, 52, 2, 0, 117, 207, 243, 253,
        0, 45, 1, 45, 1, 45, 2, { 34, 47, 17, 31 }, 4, 6, 0, 0, 0, 255, 1
    },
    /* 18: Cleric */ {
        (const u8 *)g_resident_names.class_cleric, 1, 1, 1, 0,
        81, 3, 0, 66, 2, 0, 53, 3, 0, 57, 4, 0, 60, 4, 0, 62, 2, 0, 64, 2, 50,
        65, 53, 51, 51, 51, 51, 51, 51, 2, 0, 113, 192, 0, 260,
        0, 52, 1, 52, 1, 52, 2, { 40, 46, 20, 32 }, 4, 5, 0, 0, 0, 255, 1
    },
    /* 19: Paladin */ {
        (const u8 *)g_resident_names.class_paladin, 1, 0, 1, 0,
        140, 5, 0, 115, 5, 0, 101, 4, 0, 82, 3, 0, 97, 4, 0, 88, 3, 0, 87, 3, 50,
        70, 42, 50, 50, 50, 50, 50, 50, 2, 0, 15, 178, 142, 223,
        0, 4, 3, 4, 2, 45, 2, { 58, 44, 26, 27 }, 2, 6, 5, 15, 0, 255, 2
    },
    /* 20: Dragoon */ {
        (const u8 *)g_resident_names.class_dragoon, 1, 0, 1, 0,
        150, 5, 0, 125, 5, 0, 109, 5, 0, 88, 2, 0, 105, 3, 0, 96, 3, 0, 93, 3, 50,
        60, 50, 50, 50, 50, 50, 50, 50, 2, 0, 23, 180, 0, 224,
        0, 4, 3, 4, 2, 4, 2, { 60, 34, 30, 31 }, 2, 6, 5, 17, 0, 255, 2
    },
    /* 21: Black Knight */ {
        (const u8 *)g_resident_names.class_black_knight, 1, 0, 1, 0,
        140, 5, 0, 115, 6, 0, 110, 5, 0, 82, 4, 0, 97, 4, 0, 88, 3, 0, 87, 3, 50,
        30, 45, 50, 50, 50, 50, 50, 50, 2, 0, 71, 178, 272, 222,
        0, 5, 2, 5, 2, 45, 2, { 60, 41, 28, 26 }, 2, 6, 6, 15, 0, 255, 2
    },
    /* 22: Sword Master */ {
        (const u8 *)g_resident_names.class_sword_master, 1, 0, 1, 0,
        139, 4, 0, 125, 4, 0, 98, 3, 0, 88, 3, 0, 116, 3, 0, 107, 4, 0, 115, 6, 50,
        55, 50, 50, 50, 50, 50, 50, 50, 2, 0, 24, 154, 0, 233,
        0, 4, 3, 4, 2, 17, 2, { 57, 38, 21, 25 }, 2, 6, 7, 17, 0, 255, 2
    },
    /* 23: Cataphract */ {
        (const u8 *)g_resident_names.class_cataphract, 1, 0, 1, 0,
        160, 5, 0, 122, 4, 0, 128, 6, 0, 94, 2, 0, 112, 3, 0, 90, 2, 0, 99, 3, 50,
        50, 40, 50, 50, 50, 50, 50, 50, 2, 0, 75, 179, 143, 222,
        0, 3, 2, 3, 2, 3, 2, { 53, 36, 34, 24 }, 2, 7, 8, 19, 0, 255, 2
    },
    /* 24: Beast Master */ {
        (const u8 *)g_resident_names.class_beast_master, 1, 0, 1, 0,
        140, 5, 0, 115, 5, 0, 101, 5, 0, 82, 2, 0, 88, 3, 0, 88, 3, 0, 96, 3, 50,
        42, 53, 50, 50, 50, 50, 50, 50, 4, 0, 89, 156, 0, 0,
        0, 12, 2, 12, 2, 12, 2, { 55, 31, 24, 21 }, 2, 6, 9, 15, 0, 255, 2
    },
    /* 25: Enchanter */ {
        (const u8 *)g_resident_names.class_enchanter, 1, 0, 1, 0,
        140, 4, 0, 114, 3, 0, 108, 3, 0, 108, 4, 0, 104, 4, 0, 94, 3, 0, 113, 4, 50,
        50, 50, 50, 50, 50, 50, 50, 50, 2, 0, 128, 193, 253, 232,
        0, 13, 3, 13, 2, 13, 2, { 50, 50, 22, 27 }, 2, 7, 10, 17, 0, 255, 1
    },
    /* 26: Ninja Master */ {
        (const u8 *)g_resident_names.class_ninja_master, 1, 0, 1, 0,
        130, 4, 0, 116, 3, 0, 92, 3, 0, 92, 4, 0, 98, 3, 0, 110, 5, 0, 97, 4, 50,
        35, 50, 51, 51, 51, 51, 51, 51, 3, 0, 95, 157, 0, 237,
        0, 6, 3, 6, 2, 50, 2, { 48, 48, 21, 25 }, 2, 5, 11, 15, 0, 255, 2
    },
    /* 27: Archmage */ {
        (const u8 *)g_resident_names.class_archmage, 1, 0, 1, 0,
        128, 3, 0, 103, 2, 0, 98, 2, 0, 121, 6, 0, 105, 4, 0, 85, 2, 0, 93, 2, 50,
        28, 50, 53, 53, 53, 53, 53, 53, 2, 0, 118, 193, 243, 253,
        0, 45, 1, 45, 2, 46, 2, { 36, 43, 19, 31 }, 2, 6, 12, 17, 0, 255, 1
    },
    /* 28: Diana */ {
        (const u8 *)g_resident_names.class_diana, 1, 1, 1, 0,
        129, 4, 0, 114, 4, 0, 99, 4, 0, 93, 3, 0, 107, 3, 0, 109, 4, 0, 122, 5, 50,
        45, 50, 50, 50, 50, 50, 50, 50, 3, 0, 111, 156, 0, 235,
        0, 14, 1, 14, 2, 14, 3, { 54, 39, 23, 24 }, 4, 6, 13, 17, 0, 255, 2
    },
    /* 29: Dragon Master */ {
        (const u8 *)g_resident_names.class_dragon_master, 1, 1, 1, 0,
        140, 5, 0, 125, 5, 0, 110, 4, 0, 104, 2, 0, 107, 3, 0, 98, 3, 0, 111, 3, 50,
        57, 55, 50, 50, 50, 50, 50, 50, 2, 0, 43, 158, 0, 235,
        0, 1, 2, 1, 2, 1, 2, { 53, 40, 25, 25 }, 4, 6, 14, 17, 0, 255, 2
    },
    /* 30: Freya */ {
        (const u8 *)g_resident_names.class_freya, 1, 1, 1, 0,
        129, 4, 0, 114, 4, 0, 99, 3, 0, 104, 4, 0, 107, 4, 0, 109, 3, 0, 111, 3, 50,
        62, 40, 50, 50, 50, 50, 50, 50, 5, 0, 77, 169, 136, 222,
        0, 5, 2, 5, 2, 46, 2, { 51, 49, 23, 27 }, 4, 6, 15, 17, 0, 255, 2
    },
    /* 31: Siren */ {
        (const u8 *)g_resident_names.class_siren, 1, 1, 1, 0,
        125, 3, 0, 110, 2, 0, 93, 2, 0, 123, 6, 0, 126, 4, 0, 104, 2, 0, 106, 2, 50,
        33, 50, 53, 53, 53, 53, 53, 53, 2, 0, 118, 208, 243, 253,
        0, 45, 1, 45, 2, 46, 2, { 35, 45, 18, 32 }, 4, 7, 17, 19, 0, 255, 1
    },
    /* 32: Priest */ {
        (const u8 *)g_resident_names.class_priest, 1, 1, 1, 0,
        121, 4, 0, 96, 2, 0, 93, 3, 0, 107, 4, 0, 110, 5, 0, 92, 2, 0, 94, 2, 50,
        78, 53, 52, 52, 52, 52, 52, 52, 2, 0, 114, 194, 0, 260,
        0, 53, 1, 53, 1, 53, 2, { 41, 40, 22, 34 }, 4, 5, 18, 15, 0, 255, 1
    },
    /* 33: Princess */ {
        (const u8 *)g_resident_names.class_princess, 1, 1, 2, 0,
        65, 3, 0, 50, 2, 0, 45, 1, 0, 48, 4, 0, 55, 4, 0, 50, 2, 0, 52, 2, 60,
        80, 47, 50, 50, 50, 50, 50, 50, 2, 0, 133, 209, 243, 268,
        8, 45, 1, 45, 2, 46, 2, { 30, 54, 19, 27 }, 0, 0, 0, 0, 0, 255, 1
    },
    /* 34: Centurion */ {
        (const u8 *)g_resident_names.class_centurion, 1, 0, 2, 0,
        75, 4, 0, 68, 4, 0, 52, 3, 0, 62, 3, 0, 52, 4, 0, 53, 3, 0, 54, 3, 55,
        52, 40, 50, 50, 50, 50, 50, 50, 2, 0, 2, 177, 142, 222,
        0, 4, 2, 4, 1, 4, 1, { 57, 36, 20, 26 }, 0, 0, 0, 0, 0, 255, 2
    },
    /* 35: Centurion */ {
        (const u8 *)g_resident_names.class_centurion, 1, 1, 2, 0,
        71, 4, 0, 62, 4, 0, 50, 3, 0, 68, 3, 0, 55, 4, 0, 57, 3, 0, 52, 3, 56,
        54, 40, 50, 50, 50, 50, 50, 50, 2, 0, 2, 177, 136, 223,
        0, 4, 2, 4, 1, 4, 1, { 55, 38, 20, 27 }, 0, 0, 0, 0, 0, 255, 2
    },
    /* 36: Angel Knight */ {
        (const u8 *)g_resident_names.class_angel_knight, 1, 1, 1, 0,
        70, 3, 0, 55, 3, 0, 47, 3, 0, 58, 2, 0, 59, 3, 0, 53, 3, 0, 55, 4, 50,
        52, 40, 50, 52, 52, 52, 59, 45, 1, 0, 45, 168, 142, 0,
        0, 3, 2, 28, 1, 28, 2, { 54, 31, 23, 35 }, 0, 0, 0, 0, 0, 255, 2
    },
    /* 37: Seraph */ {
        (const u8 *)g_resident_names.class_seraph, 1, 1, 1, 0,
        134, 3, 0, 119, 3, 0, 111, 3, 0, 106, 3, 0, 123, 3, 0, 117, 3, 0, 135, 5, 50,
        54, 42, 50, 52, 52, 52, 65, 43, 1, 0, 45, 169, 142, 0,
        0, 3, 2, 28, 2, 29, 2, { 56, 35, 24, 37 }, 36, 17, 0, 0, 0, 255, 2
    },
    /* 38: Lich */ {
        (const u8 *)g_resident_names.class_lich, 1, 4, 1, 0,
        76, 2, 0, 55, 2, 0, 53, 2, 0, 22, 6, 0, 49, 4, 0, 44, 2, 0, 48, 3, 49,
        15, 59, 59, 59, 59, 59, 42, 68, 2, 0, 124, 202, 248, 271,
        8, 46, 2, 46, 2, 46, 3, { 30, 36, 30, 41 }, 0, 0, 0, 0, 0, 255, 1
    },
    /* 39: Hawkman */ {
        (const u8 *)g_resident_names.class_hawkman, 1, 0, 0, 0,
        78, 3, 0, 57, 3, 0, 48, 2, 0, 42, 2, 0, 45, 2, 0, 51, 3, 0, 45, 2, 52,
        50, 50, 50, 50, 50, 50, 50, 50, 1, 0, 49, 155, 0, 232,
        0, 9, 2, 9, 1, 9, 1, { 51, 26, 21, 21 }, 0, 0, 0, 0, 0, 255, 2
    },
    /* 40: Vultan */ {
        (const u8 *)g_resident_names.class_vultan, 1, 0, 1, 0,
        122, 4, 0, 101, 4, 0, 81, 3, 0, 75, 2, 0, 78, 3, 0, 95, 5, 0, 78, 3, 54,
        62, 50, 50, 50, 50, 50, 50, 50, 1, 0, 50, 156, 0, 233,
        0, 9, 2, 9, 1, 18, 2, { 53, 31, 25, 24 }, 39, 12, 0, 0, 0, 255, 2
    },
    /* 41: Raven */ {
        (const u8 *)g_resident_names.class_raven, 1, 0, 1, 0,
        118, 4, 0, 97, 4, 0, 78, 3, 0, 72, 2, 0, 75, 3, 0, 91, 4, 0, 75, 4, 53,
        39, 50, 50, 50, 50, 50, 50, 50, 1, 0, 51, 156, 0, 222,
        0, 9, 2, 9, 1, 19, 2, { 55, 30, 24, 22 }, 39, 11, 0, 0, 0, 255, 2
    },
    /* 42: Werewolf */ {
        (const u8 *)g_resident_names.class_werewolf, 1, 0, 0, 0,
        65, 5, 0, 50, 4, 0, 50, 2, 0, 50, 2, 0, 50, 2, 0, 50, 2, 0, 50, 2, 50,
        50, 50, 50, 50, 50, 50, 50, 50, 4, 0, 0, 0, 0, 0,
        0, 7, 3, 7, 2, 7, 1, { 60, 26, 29, 27 }, 0, 0, 0, 0, 0, 255, 2
    },
    /* 43: Vampire */ {
        (const u8 *)g_resident_names.class_vampire, 1, 0, 1, 0,
        58, 4, 0, 70, 3, 0, 65, 3, 0, 50, 4, 0, 61, 4, 0, 52, 3, 0, 60, 3, 50,
        30, 53, 50, 50, 50, 50, 44, 59, 2, 0, 0, 217, 0, 270,
        10, 22, 2, 22, 2, 22, 2, { 55, 31, 25, 24 }, 0, 0, 0, 0, 0, 255, 2
    },
    /* 44: Vampire */ {
        (const u8 *)g_resident_names.class_vampire, 1, 0, 1, 0,
        58, 4, 0, 70, 3, 0, 65, 3, 0, 50, 4, 0, 61, 4, 0, 52, 3, 0, 60, 3, 50,
        30, 96, 96, 96, 96, 96, 60, 96, 7, 0, 0, 217, 0, 270,
        10, 15, 1, 15, 1, 16, 1, { 0, 0, 99, 99 }, 0, 0, 0, 0, 0, 255, 2
    },
    /* 45: Zombie */ {
        (const u8 *)g_resident_names.class_zombie, 1, 0, 0, 0,
        70, 4, 0, 50, 3, 0, 50, 2, 0, 40, 1, 0, 46, 2, 0, 42, 2, 0, 45, 2, 50,
        20, 50, 50, 50, 50, 50, 50, 50, 6, 0, 0, 205, 0, 0,
        0, 8, 2, 8, 1, 8, 1, { 50, 26, 21, 22 }, 0, 0, 0, 0, 0, 255, 2
    },
    /* 46: Zombie */ {
        (const u8 *)g_resident_names.class_zombie, 1, 1, 0, 0,
        65, 3, 0, 50, 3, 0, 45, 1, 0, 45, 1, 0, 48, 2, 0, 43, 2, 0, 46, 2, 50,
        20, 50, 50, 50, 50, 50, 50, 50, 6, 0, 0, 205, 0, 0,
        0, 8, 2, 8, 1, 8, 1, { 49, 26, 20, 23 }, 0, 0, 0, 0, 0, 255, 2
    },
    /* 47: Skeleton */ {
        (const u8 *)g_resident_names.class_skeleton, 1, 4, 0, 0,
        65, 3, 0, 50, 4, 0, 40, 1, 0, 50, 1, 0, 51, 2, 0, 45, 3, 0, 45, 3, 50,
        15, 50, 50, 50, 50, 50, 50, 50, 2, 0, 49, 190, 0, 0,
        0, 9, 2, 9, 1, 9, 1, { 55, 26, 18, 37 }, 0, 0, 0, 0, 0, 255, 2
    },
    /* 48: Ghost */ {
        (const u8 *)g_resident_names.class_ghost, 1, 4, 0, 0,
        65, 2, 0, 50, 2, 0, 40, 1, 0, 48, 4, 0, 51, 2, 0, 52, 2, 0, 55, 2, 50,
        10, 50, 50, 50, 50, 50, 50, 55, 1, 0, 0, 190, 0, 0,
        0, 54, 1, 54, 1, 54, 2, { 35, 50, 30, 22 }, 0, 0, 0, 0, 0, 255, 1
    },
    /* 49: Gorgon */ {
        (const u8 *)g_resident_names.class_gorgon, 1, 1, 1, 0,
        70, 3, 0, 62, 3, 0, 52, 2, 0, 43, 2, 0, 59, 3, 0, 58, 4, 0, 62, 4, 49,
        55, 60, 50, 50, 50, 50, 50, 50, 2, 0, 104, 155, 0, 0,
        0, 25, 1, 14, 1, 14, 2, { 52, 44, 24, 31 }, 0, 0, 0, 0, 0, 255, 2
    },
    /* 50: Pumpkinhead */ {
        (const u8 *)g_resident_names.class_pumpkinhead, 1, 0, 0, 0,
        78, 3, 0, 49, 3, 0, 55, 5, 0, 38, 1, 0, 72, 2, 0, 42, 3, 0, 66, 1, 40,
        25, 50, 50, 50, 50, 50, 50, 50, 3, 0, 0, 206, 0, 267,
        8, 26, 2, 26, 1, 27, 1, { 45, 38, 22, 24 }, 0, 0, 0, 0, 0, 255, 2
    },
    /* 51: Faerie */ {
        (const u8 *)g_resident_names.class_faerie, 1, 1, 0, 0,
        49, 2, 0, 38, 1, 0, 42, 2, 0, 45, 3, 0, 61, 5, 0, 37, 5, 0, 57, 4, 52,
        60, 50, 50, 50, 50, 50, 50, 50, 1, 0, 0, 216, 0, 0,
        2, 23, 1, 23, 1, 30, 2, { 27, 54, 15, 30 }, 0, 0, 0, 0, 0, 255, 1
    },
    /* 52: Gremlin */ {
        (const u8 *)g_resident_names.class_gremlin, 1, 0, 0, 0,
        52, 2, 0, 42, 1, 0, 40, 2, 0, 48, 4, 0, 50, 5, 0, 39, 5, 0, 54, 5, 60,
        40, 50, 50, 50, 50, 50, 50, 50, 1, 0, 0, 0, 0, 0,
        0, 24, 1, 24, 1, 31, 2, { 29, 50, 16, 29 }, 0, 0, 0, 0, 0, 255, 1
    },
    /* 53: Goblin */ {
        (const u8 *)g_resident_names.class_goblin, 1, 0, 0, 0,
        72, 4, 0, 55, 4, 0, 58, 2, 0, 52, 1, 0, 48, 2, 0, 52, 3, 0, 59, 1, 46,
        50, 50, 50, 50, 50, 50, 50, 50, 2, 0, 1, 168, 0, 0,
        0, 4, 2, 4, 1, 4, 1, { 48, 24, 20, 22 }, 0, 0, 0, 0, 0, 255, 2
    },
    /* 54: Saturos */ {
        (const u8 *)g_resident_names.class_saturos, 1, 0, 1, 0,
        78, 3, 0, 57, 3, 0, 48, 2, 0, 42, 4, 0, 45, 3, 0, 58, 3, 0, 45, 3, 52,
        60, 55, 50, 50, 50, 50, 48, 55, 3, 0, 59, 156, 0, 0,
        0, 9, 2, 9, 2, 45, 2, { 51, 46, 21, 28 }, 0, 0, 0, 0, 0, 255, 2
    },
    /* 55: Ogre */ {
        (const u8 *)g_resident_names.class_ogre, 2, 2, 0, 0,
        85, 6, 0, 88, 5, 0, 70, 4, 0, 45, 2, 0, 50, 3, 0, 40, 2, 0, 45, 2, 45,
        35, 50, 50, 50, 50, 50, 46, 59, 2, 0, 61, 155, 0, 0,
        0, 10, 3, 10, 2, 10, 1, { 59, 26, 25, 23 }, 0, 0, 0, 0, 0, 0, 4
    },
    /* 56: Young Dragon */ {
        (const u8 *)g_resident_names.class_young_dragon, 2, 2, 0, 0,
        89, 4, 0, 78, 3, 0, 72, 4, 0, 55, 1, 0, 75, 2, 0, 45, 1, 0, 58, 2, 50,
        50, 52, 50, 50, 50, 50, 50, 50, 2, 0, 0, 0, 0, 0,
        0, 8, 2, 8, 1, 8, 1, { 57, 26, 24, 24 }, 0, 0, 0, 0, 0, 255, 3
    },
    /* 57: Thunder Dragon */ {
        (const u8 *)g_resident_names.class_thunder_dragon, 2, 2, 0, 0,
        124, 5, 0, 106, 4, 0, 107, 4, 0, 69, 2, 0, 96, 3, 0, 59, 3, 0, 79, 4, 50,
        50, 54, 50, 50, 50, 50, 50, 50, 2, 0, 0, 0, 0, 0,
        0, 8, 2, 8, 1, 32, 1, { 61, 31, 27, 26 }, 56, 8, 0, 0, 0, 1, 4
    },
    /* 58: Red Dragon */ {
        (const u8 *)g_resident_names.class_red_dragon, 2, 2, 0, 0,
        124, 5, 0, 106, 5, 0, 107, 4, 0, 69, 2, 0, 96, 3, 0, 59, 3, 0, 79, 3, 50,
        50, 54, 50, 50, 50, 50, 50, 50, 4, 0, 0, 0, 0, 0,
        0, 8, 2, 8, 1, 33, 1, { 62, 32, 27, 26 }, 56, 8, 0, 0, 0, 2, 4
    },
    /* 59: Earth Dragon */ {
        (const u8 *)g_resident_names.class_earth_dragon, 2, 2, 0, 0,
        124, 6, 0, 106, 4, 0, 107, 5, 0, 69, 2, 0, 96, 3, 0, 59, 2, 0, 79, 3, 50,
        50, 54, 50, 50, 50, 50, 50, 50, 2, 0, 0, 0, 0, 0,
        0, 8, 2, 8, 1, 34, 1, { 59, 31, 29, 27 }, 56, 8, 0, 0, 0, 3, 4
    },
    /* 60: Blue Dragon */ {
        (const u8 *)g_resident_names.class_blue_dragon, 2, 2, 0, 0,
        124, 5, 0, 106, 4, 0, 107, 4, 0, 69, 2, 0, 96, 4, 0, 59, 2, 0, 79, 4, 50,
        50, 54, 50, 50, 50, 50, 50, 50, 6, 0, 0, 0, 0, 0,
        0, 8, 2, 8, 1, 35, 1, { 60, 32, 28, 28 }, 56, 8, 0, 0, 0, 4, 4
    },
    /* 61: Platinum Dragon */ {
        (const u8 *)g_resident_names.class_platinum_dragon, 2, 2, 0, 0,
        129, 5, 0, 110, 4, 0, 112, 5, 0, 71, 3, 0, 99, 3, 0, 61, 2, 0, 82, 3, 50,
        75, 55, 50, 50, 50, 50, 50, 50, 5, 0, 0, 0, 0, 0,
        0, 8, 2, 8, 1, 36, 1, { 61, 33, 28, 28 }, 56, 9, 0, 0, 0, 255, 4
    },
    /* 62: Black Dragon */ {
        (const u8 *)g_resident_names.class_black_dragon, 2, 2, 0, 0,
        129, 5, 0, 110, 5, 0, 112, 4, 0, 71, 3, 0, 99, 3, 0, 61, 2, 0, 82, 4, 50,
        25, 55, 50, 50, 50, 50, 50, 50, 2, 0, 0, 0, 0, 0,
        0, 8, 2, 8, 1, 37, 1, { 62, 32, 27, 27 }, 56, 9, 0, 0, 0, 255, 4
    },
    /* 63: Quetzalcoatl */ {
        (const u8 *)g_resident_names.class_quetzalcoatl, 2, 2, 0, 0,
        172, 6, 0, 146, 5, 0, 147, 5, 0, 93, 3, 0, 128, 4, 0, 91, 3, 0, 119, 4, 50,
        50, 57, 50, 50, 50, 50, 50, 50, 2, 0, 0, 0, 0, 0,
        0, 32, 2, 32, 2, 39, 2, { 62, 48, 28, 29 }, 56, 8, 57, 16, 0, 1, 4
    },
    /* 64: Flarebrass */ {
        (const u8 *)g_resident_names.class_flarebrass, 2, 2, 0, 0,
        172, 6, 0, 154, 5, 0, 147, 5, 0, 93, 3, 0, 128, 4, 0, 91, 3, 0, 111, 3, 50,
        50, 58, 50, 50, 50, 50, 50, 50, 4, 0, 0, 0, 0, 0,
        0, 33, 2, 33, 2, 40, 2, { 63, 49, 28, 29 }, 56, 8, 58, 16, 0, 2, 4
    },
    /* 65: Ahzi Dahaka */ {
        (const u8 *)g_resident_names.class_ahzi_dahaka, 2, 2, 0, 0,
        180, 7, 0, 146, 6, 0, 155, 6, 0, 93, 3, 0, 128, 4, 0, 83, 2, 0, 111, 3, 50,
        50, 60, 50, 50, 50, 50, 50, 50, 2, 0, 0, 0, 0, 0,
        0, 34, 2, 34, 2, 41, 2, { 60, 48, 30, 30 }, 56, 8, 59, 16, 0, 3, 4
    },
    /* 66: Hydra */ {
        (const u8 *)g_resident_names.class_hydra, 2, 2, 0, 0,
        172, 6, 0, 146, 5, 0, 147, 5, 0, 93, 3, 0, 136, 5, 0, 83, 2, 0, 119, 4, 50,
        50, 58, 50, 50, 50, 50, 50, 50, 6, 0, 0, 0, 0, 0,
        0, 35, 2, 35, 2, 42, 2, { 61, 49, 29, 31 }, 56, 8, 60, 16, 0, 4, 4
    },
    /* 67: Bahamut */ {
        (const u8 *)g_resident_names.class_bahamut, 2, 2, 0, 0,
        177, 6, 0, 150, 5, 0, 160, 6, 0, 103, 4, 0, 131, 4, 0, 85, 2, 0, 114, 3, 50,
        80, 59, 50, 50, 50, 50, 50, 50, 5, 0, 0, 0, 0, 0,
        0, 36, 2, 36, 2, 43, 2, { 62, 50, 29, 31 }, 56, 9, 61, 17, 0, 255, 4
    },
    /* 68: Tiamat */ {
        (const u8 *)g_resident_names.class_tiamat, 2, 2, 0, 0,
        177, 6, 0, 158, 5, 0, 152, 5, 0, 103, 4, 0, 131, 4, 0, 85, 2, 0, 122, 4, 50,
        20, 58, 50, 50, 50, 50, 50, 50, 2, 0, 0, 0, 0, 0,
        0, 37, 2, 37, 2, 44, 2, { 63, 49, 28, 30 }, 56, 9, 62, 17, 0, 255, 4
    },
    /* 69: Wyrm */ {
        (const u8 *)g_resident_names.class_wyrm, 2, 2, 0, 0,
        90, 3, 0, 78, 4, 0, 72, 4, 0, 54, 2, 0, 75, 2, 0, 62, 4, 0, 52, 3, 50,
        45, 50, 50, 55, 50, 50, 50, 50, 1, 0, 0, 0, 0, 0,
        0, 8, 2, 8, 2, 8, 1, { 57, 26, 24, 25 }, 0, 0, 0, 0, 0, 255, 3
    },
    /* 70: Wyvern */ {
        (const u8 *)g_resident_names.class_wyvern, 2, 2, 0, 0,
        138, 4, 0, 138, 4, 0, 132, 4, 0, 90, 2, 0, 111, 3, 0, 122, 5, 0, 100, 3, 50,
        40, 53, 50, 58, 50, 50, 50, 50, 1, 0, 0, 0, 0, 0,
        0, 8, 2, 8, 2, 33, 2, { 59, 46, 26, 26 }, 69, 13, 0, 0, 0, 255, 3
    },
    /* 71: Griffin */ {
        (const u8 *)g_resident_names.class_griffin, 2, 2, 0, 0,
        82, 3, 0, 72, 3, 0, 65, 3, 0, 58, 2, 0, 70, 2, 0, 59, 5, 0, 45, 3, 50,
        55, 50, 55, 50, 50, 50, 50, 50, 1, 0, 0, 0, 0, 0,
        0, 7, 2, 7, 1, 18, 2, { 56, 41, 24, 24 }, 0, 0, 0, 0, 0, 255, 3
    },
    /* 72: Opinincus */ {
        (const u8 *)g_resident_names.class_opinincus, 2, 2, 0, 0,
        126, 4, 0, 116, 4, 0, 109, 4, 0, 91, 3, 0, 103, 3, 0, 125, 5, 0, 89, 4, 50,
        60, 52, 58, 50, 50, 50, 50, 50, 1, 0, 0, 0, 0, 0,
        0, 7, 2, 7, 1, 20, 2, { 57, 44, 26, 25 }, 71, 12, 0, 0, 0, 255, 3
    },
    /* 73: Cockatrice */ {
        (const u8 *)g_resident_names.class_cockatrice, 2, 2, 0, 0,
        78, 4, 0, 62, 4, 0, 72, 4, 0, 52, 1, 0, 59, 2, 0, 57, 5, 0, 55, 5, 50,
        35, 50, 50, 50, 50, 50, 50, 50, 1, 0, 0, 0, 0, 0,
        0, 2, 2, 2, 1, 38, 2, { 57, 42, 28, 30 }, 0, 0, 0, 0, 0, 255, 4
    },
    /* 74: Sphinx */ {
        (const u8 *)g_resident_names.class_sphinx, 2, 2, 0, 0,
        88, 3, 0, 70, 3, 0, 60, 3, 0, 62, 5, 0, 53, 4, 0, 55, 4, 0, 59, 4, 50,
        65, 50, 53, 53, 53, 53, 53, 53, 1, 0, 0, 0, 0, 0,
        0, 7, 2, 49, 1, 49, 2, { 52, 54, 24, 35 }, 0, 0, 0, 0, 0, 255, 3
    },
    /* 75: Hellhound */ {
        (const u8 *)g_resident_names.class_hellhound, 2, 2, 0, 0,
        75, 4, 0, 82, 4, 0, 81, 4, 0, 45, 3, 0, 55, 2, 0, 45, 3, 0, 65, 2, 50,
        45, 52, 50, 55, 50, 50, 50, 50, 4, 0, 0, 0, 0, 0,
        0, 8, 3, 8, 2, 8, 1, { 60, 26, 27, 25 }, 0, 0, 0, 0, 0, 255, 4
    },
    /* 76: Cerberus */ {
        (const u8 *)g_resident_names.class_cerberus, 2, 2, 0, 0,
        130, 5, 0, 137, 5, 0, 136, 4, 0, 89, 4, 0, 88, 2, 0, 89, 3, 0, 98, 2, 50,
        30, 55, 50, 58, 50, 50, 50, 50, 4, 0, 0, 0, 0, 0,
        0, 8, 3, 8, 2, 21, 2, { 62, 46, 28, 28 }, 75, 12, 0, 0, 0, 255, 4
    },
    /* 77: Giant */ {
        (const u8 *)g_resident_names.class_giant, 1, 3, 0, 0,
        65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 255,
        255, 255, 255, 255, 255, 255, 255, 255, 7, 0, 0, 0, 0, 0,
        2, 0, 255, 0, 255, 0, 255, { 255, 255, 255, 255 }, 0, 0, 0, 0, 0, 255, 255
    },
    /* 78: Golem */ {
        (const u8 *)g_resident_names.class_golem, 2, 2, 0, 0,
        100, 4, 0, 62, 4, 0, 79, 5, 0, 31, 2, 0, 33, 2, 0, 33, 2, 0, 40, 3, 50,
        50, 65, 48, 50, 78, 58, 50, 50, 4, 0, 0, 0, 0, 0,
        0, 11, 3, 11, 2, 11, 1, { 50, 26, 40, 42 }, 0, 0, 0, 0, 0, 255, 4
    },
    /* 79: Stone Golem */ {
        (const u8 *)g_resident_names.class_stone_golem, 2, 2, 0, 0,
        140, 4, 0, 102, 4, 0, 127, 6, 0, 55, 2, 0, 57, 3, 0, 57, 2, 0, 72, 3, 50,
        48, 66, 42, 50, 82, 50, 48, 58, 4, 0, 0, 0, 0, 0,
        0, 11, 3, 11, 2, 11, 1, { 51, 26, 42, 44 }, 78, 9, 0, 0, 0, 255, 4
    },
    /* 80: Baldr Golem */ {
        (const u8 *)g_resident_names.class_baldr_golem, 2, 2, 0, 0,
        180, 4, 0, 142, 5, 0, 183, 6, 0, 79, 2, 0, 89, 3, 0, 81, 3, 0, 104, 3, 50,
        55, 68, 75, 72, 55, 48, 60, 45, 4, 0, 0, 0, 0, 0,
        0, 11, 3, 11, 2, 11, 1, { 53, 26, 44, 47 }, 78, 9, 79, 17, 0, 255, 4
    },
    /* 81: Gladiator */ {
        (const u8 *)g_resident_names.class_gladiator, 1, 0, 1, 0,
        70, 4, 0, 50, 4, 0, 50, 2, 0, 40, 3, 0, 46, 2, 0, 51, 2, 0, 45, 2, 50,
        50, 50, 52, 52, 52, 52, 52, 52, 2, 0, 1, 168, 275, 0,
        4, 4, 2, 4, 1, 45, 2, { 55, 50, 25, 24 }, 0, 0, 0, 0, 0, 255, 2
    },
    /* 82: Vanguard */ {
        (const u8 *)g_resident_names.class_vanguard, 1, 0, 2, 0,
        70, 4, 0, 50, 4, 0, 50, 2, 0, 40, 3, 0, 46, 3, 0, 51, 2, 0, 45, 3, 50,
        50, 50, 53, 53, 53, 53, 53, 53, 2, 0, 2, 169, 275, 0,
        4, 4, 2, 4, 2, 46, 2, { 58, 47, 26, 26 }, 0, 0, 0, 0, 0, 255, 2
    },
    /* 83: General */ {
        (const u8 *)g_resident_names.class_general, 1, 0, 2, 0,
        70, 5, 0, 50, 5, 0, 50, 3, 0, 40, 3, 0, 46, 3, 0, 51, 3, 0, 45, 4, 50,
        50, 50, 55, 55, 55, 55, 55, 55, 2, 0, 2, 178, 275, 0,
        4, 4, 3, 4, 2, 145, 2, { 60, 48, 29, 27 }, 0, 0, 0, 0, 0, 255, 2
    },
    /* 84: Gladiator */ {
        (const u8 *)g_resident_names.class_gladiator, 1, 0, 1, 0,
        95, 4, 0, 70, 4, 0, 65, 3, 0, 55, 2, 0, 61, 3, 0, 52, 3, 0, 60, 2, 50,
        42, 50, 52, 52, 52, 52, 55, 48, 2, 0, 2, 177, 275, 0,
        4, 4, 2, 4, 2, 4, 2, { 55, 31, 26, 25 }, 2, 6, 0, 0, 0, 255, 2
    },
    /* 85: Warrior */ {
        (const u8 *)g_resident_names.class_warrior, 1, 0, 2, 0,
        140, 5, 0, 115, 5, 0, 101, 4, 0, 82, 3, 0, 97, 4, 0, 88, 3, 0, 87, 3, 50,
        42, 50, 53, 53, 53, 53, 55, 50, 2, 0, 15, 178, 275, 0,
        4, 4, 3, 4, 2, 45, 2, { 58, 44, 28, 27 }, 2, 6, 5, 15, 0, 255, 2
    },
    /* 86: Blaze Knight */ {
        (const u8 *)g_resident_names.class_blaze_knight, 1, 1, 1, 0,
        85, 3, 0, 70, 3, 0, 55, 3, 0, 60, 3, 0, 63, 3, 0, 65, 3, 0, 67, 3, 50,
        48, 52, 60, 53, 53, 53, 58, 50, 5, 0, 74, 167, 135, 0,
        0, 5, 2, 5, 1, 51, 2, { 50, 50, 24, 27 }, 4, 6, 0, 0, 0, 255, 2
    },
    /* 87: Rune Knight */ {
        (const u8 *)g_resident_names.class_rune_knight, 1, 1, 2, 0,
        129, 4, 0, 114, 4, 0, 99, 3, 0, 104, 4, 0, 107, 4, 0, 109, 3, 0, 111, 3, 50,
        48, 50, 62, 55, 55, 55, 60, 52, 5, 0, 77, 169, 136, 0,
        0, 5, 2, 5, 2, 46, 2, { 54, 52, 25, 30 }, 4, 6, 15, 17, 0, 255, 2
    },
    /* 88: Lord */ {
        (const u8 *)g_resident_names.class_lord, 1, 0, 2, 0,
        70, 5, 0, 50, 5, 0, 50, 5, 0, 40, 3, 0, 46, 4, 0, 51, 3, 0, 45, 3, 54,
        50, 50, 53, 53, 53, 53, 53, 53, 2, 0, 27, 172, 276, 0,
        4, 4, 3, 4, 3, 45, 2, { 61, 48, 29, 29 }, 0, 0, 0, 0, 0, 2, 2
    },
    /* 89: General */ {
        (const u8 *)g_resident_names.class_general, 1, 0, 2, 0,
        70, 5, 0, 50, 5, 0, 50, 3, 0, 40, 3, 0, 46, 3, 0, 55, 3, 0, 45, 4, 50,
        58, 50, 53, 53, 53, 53, 53, 53, 2, 0, 39, 182, 276, 0,
        5, 4, 3, 4, 2, 153, 2, { 59, 48, 27, 29 }, 0, 0, 0, 0, 0, 1, 2
    },
    /* 90: Beast Master */ {
        (const u8 *)g_resident_names.class_beast_master, 1, 0, 1, 0,
        145, 5, 0, 120, 5, 0, 106, 5, 0, 87, 2, 0, 93, 3, 0, 93, 3, 0, 101, 3, 48,
        42, 50, 50, 50, 50, 50, 50, 50, 4, 0, 89, 156, 0, 0,
        0, 12, 2, 12, 2, 12, 2, { 57, 33, 26, 23 }, 2, 6, 9, 15, 90, 1, 2
    },
    /* 91: Priest */ {
        (const u8 *)g_resident_names.class_priest, 1, 1, 1, 0,
        126, 4, 0, 101, 2, 0, 98, 3, 0, 112, 4, 0, 115, 5, 0, 97, 2, 0, 99, 2, 55,
        78, 50, 54, 54, 54, 54, 59, 49, 2, 0, 114, 194, 0, 260,
        0, 53, 1, 53, 1, 53, 2, { 43, 44, 24, 36 }, 4, 5, 18, 15, 91, 3, 1
    },
    /* 92: Warlock */ {
        (const u8 *)g_resident_names.class_warlock, 1, 0, 1, 0,
        128, 3, 0, 103, 2, 0, 98, 2, 0, 121, 6, 0, 105, 4, 0, 85, 2, 0, 93, 2, 51,
        31, 50, 55, 55, 55, 55, 50, 60, 2, 0, 125, 193, 243, 253,
        1, 47, 1, 45, 2, 46, 2, { 38, 45, 21, 33 }, 2, 6, 12, 17, 0, 4, 1
    },
    /* 93: Grappler */ {
        (const u8 *)g_resident_names.class_grappler, 1, 0, 1, 0,
        60, 4, 0, 60, 3, 0, 36, 3, 0, 22, 4, 0, 42, 3, 0, 26, 5, 0, 27, 4, 47,
        52, 50, 50, 50, 50, 50, 50, 50, 2, 0, 96, 160, 0, 233,
        0, 6, 3, 6, 2, 158, 2, { 54, 42, 23, 26 }, 0, 0, 0, 0, 114, 1, 2
    },
    /* 94: Centurion */ {
        (const u8 *)g_resident_names.class_centurion, 1, 1, 2, 0,
        71, 4, 0, 62, 4, 0, 50, 3, 0, 68, 3, 0, 55, 4, 0, 57, 3, 0, 52, 3, 56,
        54, 48, 50, 50, 50, 50, 50, 50, 2, 0, 2, 177, 136, 223,
        0, 4, 2, 4, 2, 4, 1, { 58, 38, 20, 27 }, 0, 0, 0, 0, 94, 2, 2
    },
    /* 95: Lycanthrope */ {
        (const u8 *)g_resident_names.class_lycanthrope, 1, 0, 1, 0,
        70, 5, 0, 50, 5, 0, 50, 5, 0, 40, 3, 0, 46, 4, 0, 42, 4, 0, 45, 4, 46,
        19, 48, 50, 50, 50, 50, 50, 50, 2, 0, 2, 177, 0, 0,
        0, 4, 2, 4, 1, 4, 1, { 55, 31, 25, 24 }, 0, 0, 0, 0, 0, 2, 2
    },
    /* 96: Werewolf */ {
        (const u8 *)g_resident_names.class_werewolf, 1, 0, 1, 0,
        70, 5, 0, 50, 5, 0, 50, 5, 0, 40, 3, 0, 46, 4, 0, 42, 4, 0, 45, 4, 46,
        19, 50, 55, 55, 55, 55, 50, 60, 2, 0, 2, 177, 0, 0,
        15, 7, 3, 7, 2, 7, 1, { 62, 32, 33, 31 }, 0, 0, 0, 0, 0, 2, 2
    },
    /* 97: Solidblade */ {
        (const u8 *)g_resident_names.class_solidblade, 1, 0, 2, 0,
        70, 5, 0, 53, 5, 0, 50, 5, 0, 41, 4, 0, 46, 4, 0, 42, 3, 0, 45, 4, 52,
        71, 50, 53, 53, 53, 53, 55, 53, 2, 0, 15, 168, 275, 0,
        4, 4, 3, 4, 2, 125, 2, { 58, 49, 28, 30 }, 0, 0, 0, 0, 0, 4, 2
    },
    /* 98: Overlord */ {
        (const u8 *)g_resident_names.class_overlord, 1, 0, 1, 0,
        70, 4, 0, 51, 3, 0, 50, 5, 0, 49, 5, 0, 46, 4, 0, 42, 4, 0, 45, 5, 42,
        50, 52, 50, 50, 50, 50, 50, 50, 2, 0, 47, 218, 166, 0,
        0, 1, 2, 1, 2, 127, 2, { 50, 58, 26, 32 }, 0, 0, 0, 0, 0, 3, 2
    },
    /* 99: Dark Prince */ {
        (const u8 *)g_resident_names.class_dark_prince, 1, 0, 1, 0,
        70, 5, 0, 55, 5, 0, 50, 4, 0, 42, 4, 0, 46, 5, 0, 42, 4, 0, 45, 4, 50,
        50, 58, 50, 50, 50, 50, 50, 50, 2, 0, 21, 183, 273, 0,
        0, 4, 2, 4, 2, 97, 2, { 50, 53, 32, 31 }, 0, 0, 0, 0, 0, 4, 2
    },
    /* 100: Special Class */ {
        (const u8 *)g_resident_names.class_special_class, 1, 3, 0, 0,
        65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 255,
        255, 255, 255, 255, 255, 255, 255, 255, 7, 0, 0, 0, 0, 0,
        0, 0, 255, 0, 255, 0, 255, { 255, 255, 255, 255 }, 0, 0, 0, 0, 0, 255, 255
    },
    /* 101: Flail Monarch */ {
        (const u8 *)g_resident_names.class_flail_monarch, 1, 0, 1, 0,
        70, 5, 0, 48, 4, 0, 50, 4, 0, 46, 5, 0, 46, 5, 0, 42, 4, 0, 45, 3, 50,
        50, 55, 50, 50, 50, 50, 50, 50, 2, 0, 126, 219, 274, 269,
        0, 119, 2, 119, 2, 120, 2, { 50, 54, 28, 30 }, 0, 0, 0, 0, 0, 2, 2
    },
    /* 102: Death Templar */ {
        (const u8 *)g_resident_names.class_death_templar, 1, 0, 2, 0,
        70, 5, 0, 46, 5, 0, 50, 5, 0, 44, 4, 0, 46, 5, 0, 42, 4, 0, 45, 5, 50,
        50, 55, 50, 50, 50, 50, 50, 50, 2, 0, 17, 185, 277, 0,
        0, 4, 3, 4, 2, 132, 2, { 50, 52, 30, 32 }, 0, 0, 0, 0, 0, 1, 2
    },
    /* 103: Temple Command */ {
        (const u8 *)g_resident_names.class_temple_command, 1, 0, 1, 0,
        70, 5, 0, 55, 4, 0, 50, 5, 0, 44, 5, 0, 46, 4, 0, 42, 4, 0, 45, 4, 50,
        50, 55, 50, 50, 50, 50, 50, 50, 2, 0, 46, 181, 0, 0,
        0, 3, 3, 3, 2, 49, 2, { 50, 52, 30, 32 }, 0, 0, 0, 0, 0, 2, 2
    },
    /* 104: Temple Command */ {
        (const u8 *)g_resident_names.class_temple_command, 1, 0, 1, 0,
        70, 5, 0, 55, 4, 0, 50, 4, 0, 41, 2, 0, 46, 3, 0, 42, 3, 0, 45, 5, 50,
        50, 54, 50, 50, 50, 50, 50, 50, 2, 0, 44, 173, 0, 0,
        0, 4, 3, 4, 2, 157, 2, { 50, 51, 30, 32 }, 0, 0, 0, 0, 0, 4, 2
    },
    /* 105: Temple Command */ {
        (const u8 *)g_resident_names.class_temple_command, 1, 0, 1, 0,
        70, 5, 0, 53, 4, 0, 50, 4, 0, 45, 4, 0, 46, 4, 0, 42, 3, 0, 45, 4, 50,
        50, 54, 50, 50, 50, 50, 50, 50, 2, 0, 6, 179, 0, 0,
        0, 4, 3, 4, 2, 46, 2, { 50, 51, 30, 32 }, 0, 0, 0, 0, 0, 3, 2
    },
    /* 106: Temple Command */ {
        (const u8 *)g_resident_names.class_temple_command, 1, 0, 1, 0,
        70, 5, 0, 50, 4, 0, 50, 4, 0, 45, 3, 0, 46, 3, 0, 42, 3, 0, 45, 3, 50,
        50, 54, 50, 50, 50, 50, 50, 50, 2, 0, 3, 179, 0, 0,
        0, 4, 3, 4, 2, 17, 2, { 50, 44, 30, 32 }, 0, 0, 0, 0, 105, 1, 2
    },
    /* 107: Temple Command */ {
        (const u8 *)g_resident_names.class_temple_command, 1, 0, 1, 0,
        70, 5, 0, 50, 4, 0, 50, 4, 0, 45, 3, 0, 46, 3, 0, 42, 3, 0, 45, 3, 50,
        50, 54, 50, 50, 50, 50, 50, 50, 2, 0, 15, 179, 0, 0,
        0, 4, 3, 4, 2, 17, 2, { 50, 44, 30, 32 }, 0, 0, 0, 0, 105, 1, 2
    },
    /* 108: Vanity */ {
        (const u8 *)g_resident_names.class_vanity, 1, 0, 2, 0,
        70, 5, 0, 52, 4, 0, 50, 3, 0, 42, 4, 0, 46, 3, 0, 42, 3, 0, 45, 3, 45,
        50, 50, 50, 50, 50, 50, 50, 50, 2, 0, 43, 159, 0, 0,
        0, 1, 2, 1, 2, 131, 2, { 50, 51, 30, 30 }, 0, 0, 0, 0, 0, 1, 2
    },
    /* 109: Vanity */ {
        (const u8 *)g_resident_names.class_vanity, 1, 0, 2, 0,
        70, 5, 0, 52, 4, 0, 50, 3, 0, 42, 4, 0, 46, 3, 0, 42, 3, 0, 45, 3, 48,
        50, 50, 50, 50, 50, 50, 50, 50, 2, 0, 44, 160, 0, 0,
        0, 1, 2, 1, 2, 46, 2, { 50, 51, 30, 30 }, 0, 0, 0, 0, 108, 2, 2
    },
    /* 110: Vanity */ {
        (const u8 *)g_resident_names.class_vanity, 1, 0, 2, 0,
        70, 5, 0, 52, 5, 0, 50, 3, 0, 42, 5, 0, 46, 4, 0, 42, 3, 0, 45, 3, 51,
        50, 50, 50, 50, 50, 50, 50, 50, 2, 0, 44, 163, 0, 0,
        0, 1, 2, 1, 2, 46, 2, { 50, 51, 30, 30 }, 0, 0, 0, 0, 108, 3, 2
    },
    /* 111: Superior Knight */ {
        (const u8 *)g_resident_names.class_superior_knight, 1, 0, 1, 0,
        70, 5, 0, 49, 5, 0, 50, 4, 0, 52, 3, 0, 46, 4, 0, 42, 3, 0, 45, 3, 48,
        68, 50, 55, 55, 55, 55, 55, 55, 2, 0, 2, 177, 142, 0,
        0, 4, 2, 4, 2, 4, 2, { 58, 41, 26, 24 }, 0, 0, 0, 0, 0, 1, 2
    },
    /* 112: Superior Knight */ {
        (const u8 *)g_resident_names.class_superior_knight, 1, 0, 1, 0,
        70, 5, 0, 49, 5, 0, 50, 4, 0, 55, 3, 0, 46, 4, 0, 42, 3, 0, 45, 4, 50,
        70, 50, 55, 55, 55, 55, 55, 55, 2, 0, 2, 177, 142, 0,
        0, 4, 2, 4, 2, 4, 2, { 59, 40, 28, 23 }, 0, 0, 0, 0, 0, 2, 2
    },
    /* 113: Gatekeeper */ {
        (const u8 *)g_resident_names.class_gatekeeper, 1, 0, 1, 0,
        70, 4, 0, 52, 5, 0, 50, 2, 0, 40, 2, 0, 46, 2, 0, 32, 4, 0, 45, 2, 50,
        50, 42, 50, 50, 50, 50, 50, 50, 2, 0, 35, 189, 0, 230,
        0, 4, 3, 4, 2, 4, 2, { 58, 43, 30, 31 }, 0, 0, 0, 0, 0, 3, 2
    },
    /* 114: Grappler */ {
        (const u8 *)g_resident_names.class_grappler, 1, 0, 1, 0,
        74, 4, 0, 46, 4, 0, 50, 3, 0, 36, 3, 0, 42, 3, 0, 26, 5, 0, 41, 3, 46,
        55, 50, 50, 50, 50, 50, 50, 50, 2, 0, 95, 159, 0, 233,
        0, 6, 2, 6, 2, 158, 1, { 54, 42, 22, 24 }, 0, 0, 0, 0, 0, 255, 2
    },
    /* 115: Knight Templar */ {
        (const u8 *)g_resident_names.class_knight_templar, 1, 0, 1, 0,
        70, 4, 0, 50, 3, 0, 50, 2, 0, 49, 4, 0, 46, 4, 0, 42, 3, 0, 45, 3, 50,
        50, 40, 50, 50, 50, 50, 50, 50, 2, 0, 2, 178, 143, 229,
        0, 4, 3, 4, 2, 45, 2, { 54, 44, 20, 22 }, 0, 0, 0, 0, 0, 255, 2
    },
    /* 116: Daemon */ {
        (const u8 *)g_resident_names.class_daemon, 1, 0, 2, 0,
        70, 4, 0, 50, 3, 0, 50, 2, 0, 40, 4, 0, 46, 4, 0, 40, 3, 0, 45, 3, 50,
        42, 50, 50, 50, 50, 50, 47, 59, 2, 0, 59, 0, 0, 0,
        0, 9, 2, 9, 1, 45, 2, { 55, 50, 20, 22 }, 0, 0, 0, 0, 0, 0, 2
    },
    /* 117: Phalanx */ {
        (const u8 *)g_resident_names.class_phalanx, 1, 0, 1, 0,
        100, 4, 0, 74, 3, 0, 68, 4, 0, 58, 2, 0, 64, 3, 0, 54, 2, 0, 63, 2, 50,
        50, 50, 50, 50, 50, 50, 50, 50, 2, 0, 74, 168, 144, 220,
        0, 3, 2, 3, 1, 3, 1, { 55, 34, 33, 24 }, 2, 7, 0, 0, 117, 3, 2
    },
    /* 118: Berserker */ {
        (const u8 *)g_resident_names.class_berserker, 1, 0, 1, 0,
        95, 4, 0, 70, 4, 0, 65, 4, 0, 55, 2, 0, 61, 3, 0, 52, 3, 0, 60, 2, 48,
        40, 50, 50, 48, 51, 50, 50, 50, 2, 0, 48, 155, 0, 220,
        0, 9, 2, 9, 1, 9, 1, { 63, 29, 30, 25 }, 2, 6, 0, 0, 118, 2, 2
    },
    /* 119: Cleric */ {
        (const u8 *)g_resident_names.class_cleric, 1, 1, 1, 0,
        81, 3, 0, 66, 2, 0, 53, 3, 0, 57, 4, 0, 60, 4, 0, 62, 2, 0, 64, 2, 50,
        65, 50, 51, 51, 51, 51, 51, 51, 2, 0, 113, 192, 0, 260,
        0, 52, 1, 52, 1, 52, 2, { 40, 48, 20, 35 }, 4, 5, 0, 0, 119, 4, 1
    },
    /* 120: Archer */ {
        (const u8 *)g_resident_names.class_archer, 1, 1, 1, 0,
        85, 3, 0, 70, 3, 0, 55, 3, 0, 60, 2, 0, 63, 3, 0, 65, 3, 0, 67, 4, 50,
        48, 50, 50, 50, 50, 50, 50, 50, 3, 0, 103, 155, 0, 231,
        0, 14, 1, 14, 2, 14, 2, { 54, 39, 25, 28 }, 4, 6, 0, 0, 120, 1, 2
    },
    /* 121: Hawkman */ {
        (const u8 *)g_resident_names.class_hawkman, 1, 0, 1, 0,
        78, 4, 0, 57, 4, 0, 48, 3, 0, 42, 2, 0, 45, 3, 0, 51, 5, 0, 45, 3, 56,
        45, 50, 51, 50, 51, 51, 51, 51, 1, 0, 49, 155, 0, 232,
        0, 9, 2, 9, 1, 9, 1, { 53, 31, 25, 26 }, 0, 0, 0, 0, 121, 1, 2
    },
    /* 122: Siren */ {
        (const u8 *)g_resident_names.class_siren, 1, 1, 1, 0,
        125, 3, 0, 110, 2, 0, 93, 2, 0, 123, 6, 0, 126, 4, 0, 104, 2, 0, 106, 2, 50,
        33, 50, 52, 52, 52, 52, 52, 52, 2, 0, 118, 208, 243, 253,
        0, 45, 1, 45, 2, 46, 2, { 35, 49, 20, 49 }, 4, 7, 17, 19, 122, 4, 1
    },
    /* 123: Enchanter */ {
        (const u8 *)g_resident_names.class_enchanter, 1, 0, 1, 0,
        140, 4, 0, 114, 3, 0, 108, 3, 0, 108, 4, 0, 104, 4, 0, 94, 3, 0, 113, 4, 50,
        50, 50, 52, 52, 52, 52, 52, 52, 2, 0, 128, 193, 253, 232,
        0, 13, 3, 13, 2, 13, 2, { 55, 50, 27, 41 }, 2, 7, 10, 17, 123, 3, 1
    },
    /* 124: Black Knight */ {
        (const u8 *)g_resident_names.class_black_knight, 1, 0, 1, 0,
        140, 5, 0, 115, 6, 0, 110, 5, 0, 82, 4, 0, 97, 4, 0, 88, 3, 0, 87, 3, 50,
        30, 50, 50, 50, 50, 50, 50, 50, 2, 0, 71, 178, 272, 222,
        0, 5, 2, 5, 2, 45, 2, { 61, 41, 31, 30 }, 2, 6, 6, 15, 124, 2, 2
    },
    /* 125: Special Class */ {
        (const u8 *)g_resident_names.class_special_class, 1, 3, 0, 0,
        65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 255,
        255, 255, 255, 255, 255, 255, 255, 255, 7, 0, 0, 0, 0, 0,
        0, 0, 255, 0, 255, 0, 255, { 255, 255, 255, 255 }, 0, 0, 0, 0, 0, 255, 255
    },
    /* 126: Special Class */ {
        (const u8 *)g_resident_names.class_special_class, 1, 3, 0, 0,
        65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 255,
        255, 255, 255, 255, 255, 255, 255, 255, 7, 0, 0, 0, 0, 0,
        0, 0, 255, 0, 255, 0, 255, { 255, 255, 255, 255 }, 0, 0, 0, 0, 0, 255, 255
    },
    /* 127: Special Class */ {
        (const u8 *)g_resident_names.class_special_class, 1, 3, 0, 0,
        65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 255,
        255, 255, 255, 255, 255, 255, 255, 255, 7, 0, 0, 0, 0, 0,
        0, 0, 255, 0, 255, 0, 255, { 255, 255, 255, 255 }, 0, 0, 0, 0, 0, 255, 255
    },
    /* 128: Special Class */ {
        (const u8 *)g_resident_names.class_special_class, 1, 3, 0, 0,
        65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 255,
        255, 255, 255, 255, 255, 255, 255, 255, 7, 0, 0, 0, 0, 0,
        0, 0, 255, 0, 255, 0, 255, { 255, 255, 255, 255 }, 0, 0, 0, 0, 0, 255, 255
    },
    /* 129: Special Class */ {
        (const u8 *)g_resident_names.class_special_class, 1, 3, 0, 0,
        65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 255,
        255, 255, 255, 255, 255, 255, 255, 255, 7, 0, 0, 0, 0, 0,
        0, 0, 255, 0, 255, 0, 255, { 255, 255, 255, 255 }, 0, 0, 0, 0, 0, 255, 255
    },
    /* 130: Barkeep */ {
        (const u8 *)g_resident_names.class_barkeep, 1, 3, 0, 0,
        65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 255,
        255, 255, 255, 255, 255, 255, 255, 255, 7, 0, 0, 0, 0, 0,
        0, 0, 255, 0, 255, 0, 255, { 255, 255, 255, 255 }, 0, 0, 0, 0, 0, 255, 255
    },
    /* 131: Elderly Man */ {
        (const u8 *)g_resident_names.class_elderly_man, 1, 3, 0, 0,
        65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 255,
        255, 255, 255, 255, 255, 255, 255, 255, 7, 0, 0, 0, 0, 0,
        0, 0, 255, 0, 255, 0, 255, { 255, 255, 255, 255 }, 0, 0, 0, 0, 0, 255, 255
    },
    /* 132: Commoner (male) */ {
        (const u8 *)g_resident_names.class_commoner_male, 1, 3, 0, 0,
        65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 255,
        255, 255, 255, 255, 255, 255, 255, 255, 7, 0, 0, 0, 0, 0,
        0, 0, 255, 0, 255, 0, 255, { 255, 255, 255, 255 }, 0, 0, 0, 0, 0, 255, 255
    },
    /* 133: Commoner (female) */ {
        (const u8 *)g_resident_names.class_commoner_female, 1, 3, 0, 0,
        65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 255,
        255, 255, 255, 255, 255, 255, 255, 255, 7, 0, 0, 0, 0, 0,
        0, 0, 255, 0, 255, 0, 255, { 255, 255, 255, 255 }, 0, 0, 0, 0, 0, 255, 255
    },
    /* 134: Danika (normal) */ {
        (const u8 *)g_resident_names.class_danika_normal, 1, 3, 0, 0,
        65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 0, 65535, 255, 255,
        255, 255, 255, 255, 255, 255, 255, 255, 7, 0, 0, 0, 0, 0,
        0, 0, 255, 0, 255, 0, 255, { 255, 255, 255, 255 }, 0, 0, 0, 0, 0, 255, 255
    },
    /* 135: Danika */ {
        (const u8 *)g_resident_names.class_danika, 1, 2, 1, 0,
        270, 6, 0, 115, 5, 0, 120, 5, 0, 82, 3, 0, 97, 4, 0, 88, 3, 0, 87, 3, 50,
        70, 62, 58, 62, 68, 62, 62, 62, 7, 0, 0, 0, 0, 0,
        0, 117, 2, 117, 2, 117, 2, { 58, 58, 38, 50 }, 0, 0, 0, 0, 0, 3, 2
    },
    /* 136: Danika */ {
        (const u8 *)g_resident_names.class_danika, 1, 2, 0, 0,
        240, 6, 0, 115, 5, 0, 101, 4, 0, 82, 3, 0, 97, 4, 0, 88, 3, 0, 87, 3, 50,
        70, 60, 56, 60, 66, 60, 60, 60, 7, 0, 0, 0, 0, 0,
        0, 34, 2, 34, 2, 34, 2, { 58, 32, 37, 49 }, 0, 0, 0, 0, 0, 3, 2
    },
    /* 137: Archer */ {
        (const u8 *)g_resident_names.class_archer, 1, 1, 1, 0,
        85, 3, 0, 70, 3, 0, 55, 3, 0, 60, 2, 0, 63, 3, 0, 65, 3, 0, 67, 4, 50,
        48, 50, 50, 50, 50, 50, 50, 50, 3, 0, 103, 155, 0, 231,
        0, 14, 1, 14, 2, 14, 2, { 52, 38, 22, 22 }, 4, 6, 0, 0, 13, 4, 2
    },
    /* 138: Berserker */ {
        (const u8 *)g_resident_names.class_berserker, 1, 0, 1, 0,
        95, 4, 0, 70, 4, 0, 65, 4, 0, 55, 2, 0, 61, 3, 0, 52, 3, 0, 60, 2, 48,
        40, 53, 50, 48, 51, 50, 50, 50, 2, 0, 48, 155, 0, 220,
        0, 9, 2, 9, 1, 9, 1, { 58, 29, 28, 23 }, 2, 6, 0, 0, 6, 3, 2
    },
    /* 139: Beast Tamer */ {
        (const u8 *)g_resident_names.class_beast_tamer, 1, 0, 1, 0,
        95, 4, 0, 70, 4, 0, 65, 3, 0, 55, 2, 0, 61, 2, 0, 52, 3, 0, 60, 3, 50,
        40, 52, 50, 50, 50, 50, 50, 50, 4, 0, 88, 155, 0, 0,
        0, 12, 2, 12, 2, 12, 1, { 54, 29, 22, 20 }, 2, 6, 0, 0, 9, 2, 2
    },
    /* 140: Valkyrie */ {
        (const u8 *)g_resident_names.class_valkyrie, 1, 1, 1, 0,
        85, 3, 0, 70, 3, 0, 55, 3, 0, 60, 3, 0, 63, 3, 0, 65, 3, 0, 67, 3, 50,
        58, 46, 60, 50, 50, 50, 55, 48, 5, 0, 74, 167, 135, 235,
        0, 5, 2, 5, 1, 51, 2, { 48, 49, 22, 26 }, 4, 6, 0, 0, 15, 4, 2
    },
    /* 141: Wizard */ {
        (const u8 *)g_resident_names.class_wizard, 1, 0, 1, 0,
        95, 2, 0, 70, 2, 0, 65, 2, 0, 55, 5, 0, 61, 3, 0, 52, 2, 0, 60, 2, 50,
        30, 50, 52, 52, 52, 52, 52, 52, 2, 0, 117, 191, 243, 253,
        0, 45, 1, 45, 1, 45, 2, { 35, 53, 18, 30 }, 2, 6, 0, 0, 12, 1, 1
    },
    /* 142: Phalanx */ {
        (const u8 *)g_resident_names.class_phalanx, 1, 0, 1, 0,
        100, 4, 0, 74, 3, 0, 68, 4, 0, 58, 2, 0, 64, 3, 0, 54, 2, 0, 63, 2, 50,
        50, 47, 50, 50, 50, 50, 50, 50, 2, 0, 74, 168, 144, 220,
        0, 3, 2, 3, 1, 3, 1, { 50, 34, 30, 22 }, 2, 7, 0, 0, 8, 2, 2
    },
    /* 143: Berserker */ {
        (const u8 *)g_resident_names.class_berserker, 1, 0, 1, 0,
        95, 4, 0, 70, 4, 0, 65, 4, 0, 55, 2, 0, 61, 3, 0, 52, 3, 0, 60, 2, 48,
        40, 53, 50, 48, 51, 50, 50, 50, 2, 0, 48, 155, 0, 220,
        0, 9, 2, 9, 1, 9, 1, { 58, 29, 28, 23 }, 2, 6, 0, 0, 6, 1, 2
    },
    /* 144: Knight */ {
        (const u8 *)g_resident_names.class_knight, 1, 0, 1, 0,
        95, 4, 0, 70, 4, 0, 65, 3, 0, 55, 2, 0, 61, 3, 0, 52, 3, 0, 60, 2, 50,
        58, 42, 50, 50, 50, 50, 53, 46, 2, 0, 2, 177, 142, 222,
        0, 4, 2, 4, 1, 4, 1, { 55, 31, 25, 24 }, 2, 6, 0, 0, 5, 2, 2
    },
    /* 145: Ninja Master */ {
        (const u8 *)g_resident_names.class_ninja_master, 1, 0, 1, 0,
        130, 4, 0, 116, 3, 0, 92, 3, 0, 92, 4, 0, 98, 3, 0, 110, 5, 0, 97, 4, 50,
        35, 50, 51, 51, 51, 51, 51, 51, 3, 0, 95, 157, 0, 237,
        0, 6, 3, 6, 2, 50, 2, { 48, 48, 21, 25 }, 2, 5, 11, 15, 26, 3, 2
    },
    /* 146: Doll Master */ {
        (const u8 *)g_resident_names.class_doll_master, 1, 0, 1, 0,
        100, 3, 0, 74, 3, 0, 68, 3, 0, 58, 4, 0, 64, 3, 0, 54, 3, 0, 63, 4, 50,
        50, 50, 50, 50, 50, 50, 50, 50, 2, 0, 127, 191, 253, 232,
        0, 13, 2, 13, 2, 13, 1, { 48, 48, 21, 26 }, 2, 7, 0, 0, 10, 1, 1
    },
    /* 147: Knight Templar */ {
        (const u8 *)g_resident_names.class_knight_templar, 1, 0, 1, 0,
        70, 4, 0, 50, 3, 0, 50, 2, 0, 49, 4, 0, 46, 4, 0, 42, 3, 0, 45, 3, 50,
        50, 40, 50, 50, 50, 50, 50, 50, 2, 0, 2, 178, 143, 229,
        0, 4, 3, 4, 2, 45, 2, { 54, 26, 20, 22 }, 0, 0, 0, 0, 115, 2, 2
    },
    /* 148: Archmage */ {
        (const u8 *)g_resident_names.class_archmage, 1, 0, 1, 0,
        128, 3, 0, 103, 2, 0, 98, 2, 0, 121, 6, 0, 105, 4, 0, 85, 2, 0, 93, 2, 50,
        28, 50, 53, 53, 53, 53, 53, 53, 2, 0, 118, 193, 243, 253,
        0, 45, 1, 45, 2, 46, 2, { 36, 55, 19, 31 }, 2, 6, 12, 17, 27, 3, 1
    },
    /* 149: Priest */ {
        (const u8 *)g_resident_names.class_priest, 1, 1, 1, 0,
        121, 4, 0, 96, 2, 0, 93, 3, 0, 107, 4, 0, 110, 5, 0, 92, 2, 0, 94, 2, 50,
        78, 53, 52, 52, 52, 52, 52, 52, 2, 0, 114, 194, 0, 260,
        0, 53, 1, 53, 1, 53, 2, { 41, 50, 22, 34 }, 4, 5, 18, 15, 32, 4, 1
    },
    /* 150: Black Knight */ {
        (const u8 *)g_resident_names.class_black_knight, 1, 0, 1, 0,
        140, 5, 0, 115, 6, 0, 110, 5, 0, 82, 4, 0, 97, 4, 0, 88, 3, 0, 87, 3, 50,
        30, 45, 50, 50, 50, 50, 50, 50, 2, 0, 71, 178, 272, 222,
        0, 5, 2, 5, 2, 45, 2, { 60, 41, 28, 26 }, 2, 6, 6, 15, 21, 4, 2
    },
    /* 151: Dragon Master */ {
        (const u8 *)g_resident_names.class_dragon_master, 1, 1, 1, 0,
        140, 5, 0, 125, 5, 0, 110, 4, 0, 104, 2, 0, 107, 3, 0, 98, 3, 0, 111, 3, 50,
        57, 55, 50, 50, 50, 50, 50, 50, 2, 0, 43, 158, 0, 235,
        0, 1, 2, 1, 2, 1, 2, { 53, 40, 25, 25 }, 4, 6, 14, 17, 29, 2, 2
    },
    /* 152: Siren */ {
        (const u8 *)g_resident_names.class_siren, 1, 1, 1, 0,
        125, 3, 0, 110, 2, 0, 93, 2, 0, 123, 6, 0, 126, 4, 0, 104, 2, 0, 106, 2, 50,
        33, 50, 53, 53, 53, 53, 53, 53, 2, 0, 118, 208, 243, 253,
        0, 45, 1, 45, 2, 46, 2, { 35, 57, 18, 32 }, 4, 7, 17, 19, 31, 2, 1
    },
    /* 153: Saturos */ {
        (const u8 *)g_resident_names.class_saturos, 1, 0, 1, 0,
        78, 3, 0, 57, 3, 0, 48, 2, 0, 42, 4, 0, 45, 3, 0, 58, 3, 0, 45, 3, 52,
        60, 55, 50, 50, 50, 50, 48, 55, 3, 0, 59, 156, 0, 0,
        0, 9, 2, 9, 2, 45, 2, { 51, 26, 21, 28 }, 0, 0, 0, 0, 54, 2, 2
    },
    /* 154: Sword Master */ {
        (const u8 *)g_resident_names.class_sword_master, 1, 0, 1, 0,
        139, 4, 0, 125, 4, 0, 98, 3, 0, 88, 3, 0, 116, 3, 0, 107, 4, 0, 115, 6, 50,
        55, 50, 50, 50, 50, 50, 50, 50, 2, 0, 24, 154, 0, 233,
        0, 4, 3, 4, 2, 17, 2, { 57, 38, 21, 25 }, 2, 6, 7, 17, 22, 3, 2
    },
    /* 155: Knight Templar */ {
        (const u8 *)g_resident_names.class_knight_templar, 1, 0, 1, 0,
        70, 4, 0, 50, 3, 0, 50, 2, 0, 49, 4, 0, 46, 4, 0, 42, 3, 0, 45, 3, 50,
        50, 40, 50, 50, 50, 50, 50, 50, 2, 0, 2, 178, 143, 229,
        0, 4, 3, 4, 2, 45, 2, { 54, 26, 20, 22 }, 0, 0, 0, 0, 115, 2, 2
    },
    /* 156: Dragoon */ {
        (const u8 *)g_resident_names.class_dragoon, 1, 0, 1, 0,
        150, 5, 0, 125, 5, 0, 109, 5, 0, 88, 2, 0, 105, 3, 0, 96, 3, 0, 93, 3, 50,
        60, 50, 50, 50, 50, 50, 50, 50, 2, 0, 23, 180, 0, 224,
        0, 4, 3, 4, 2, 4, 2, { 60, 34, 30, 28 }, 2, 6, 5, 17, 20, 4, 2
    },
    /* 157: Gorgon */ {
        (const u8 *)g_resident_names.class_gorgon, 1, 1, 1, 0,
        70, 3, 0, 62, 3, 0, 52, 2, 0, 43, 2, 0, 59, 3, 0, 58, 4, 0, 62, 4, 49,
        55, 60, 50, 50, 50, 50, 50, 50, 2, 0, 104, 155, 0, 0,
        0, 25, 1, 14, 1, 14, 2, { 52, 44, 24, 31 }, 0, 0, 0, 0, 49, 3, 2
    },
    /* 158: Lich */ {
        (const u8 *)g_resident_names.class_lich, 1, 4, 1, 0,
        76, 2, 0, 55, 2, 0, 53, 2, 0, 22, 6, 0, 49, 4, 0, 44, 2, 0, 48, 3, 49,
        15, 59, 59, 59, 59, 59, 42, 68, 2, 0, 124, 202, 248, 271,
        0, 46, 2, 46, 2, 46, 3, { 30, 56, 30, 41 }, 0, 0, 0, 0, 38, 2, 1
    },
    /* 159: Daemon */ {
        (const u8 *)g_resident_names.class_daemon, 1, 0, 1, 0,
        70, 4, 0, 50, 3, 0, 50, 2, 0, 40, 4, 0, 46, 4, 0, 40, 3, 0, 45, 3, 50,
        42, 50, 50, 50, 50, 50, 47, 59, 2, 0, 59, 0, 0, 0,
        0, 9, 2, 9, 1, 45, 2, { 55, 26, 20, 22 }, 0, 0, 0, 0, 116, 1, 2
    },
    /* 160: Paladin */ {
        (const u8 *)g_resident_names.class_paladin, 1, 0, 1, 0,
        140, 5, 0, 115, 5, 0, 101, 4, 0, 82, 3, 0, 97, 4, 0, 88, 3, 0, 87, 3, 50,
        70, 42, 50, 50, 50, 50, 50, 50, 2, 0, 15, 178, 142, 223,
        0, 4, 3, 4, 2, 45, 2, { 58, 44, 26, 27 }, 2, 6, 5, 15, 19, 1, 2
    },
    /* 161: Danika */ {
        (const u8 *)g_resident_names.class_danika, 1, 2, 0, 0,
        240, 6, 0, 115, 5, 0, 101, 4, 0, 82, 3, 0, 97, 4, 0, 88, 3, 0, 87, 3, 50,
        70, 60, 56, 60, 66, 60, 60, 60, 7, 0, 0, 0, 0, 0,
        0, 37, 2, 37, 2, 37, 2, { 58, 32, 35, 51 }, 0, 0, 0, 0, 0, 3, 2
    },
    /* 162: Paladin */ {
        (const u8 *)g_resident_names.class_paladin, 1, 0, 1, 0,
        140, 5, 0, 115, 5, 0, 101, 4, 0, 82, 3, 0, 97, 4, 0, 88, 3, 0, 87, 3, 50,
        70, 42, 50, 50, 50, 50, 50, 50, 2, 0, 15, 178, 142, 223,
        0, 4, 3, 4, 2, 45, 2, { 58, 44, 26, 27 }, 2, 6, 5, 15, 19, 4, 2
    },
    /* 163: Witch */ {
        (const u8 *)g_resident_names.class_witch, 1, 1, 2, 0,
        89, 3, 0, 74, 2, 0, 57, 2, 0, 63, 5, 0, 66, 4, 0, 68, 3, 0, 70, 3, 62,
        45, 50, 50, 50, 50, 50, 50, 50, 2, 0, 117, 207, 243, 236,
        0, 47, 1, 47, 1, 47, 2, { 36, 56, 20, 33 }, 4, 7, 0, 0, 0, 2, 1
    },
    /* 164: Death Bahamut */ {
        (const u8 *)g_resident_names.class_death_bahamut, 2, 2, 1, 0,
        177, 6, 0, 150, 5, 0, 160, 6, 0, 103, 4, 0, 131, 4, 0, 85, 2, 0, 114, 3, 50,
        80, 59, 50, 50, 50, 50, 60, 50, 5, 0, 0, 0, 0, 0,
        1, 8, 1, 36, 1, 138, 1, { 62, 50, 29, 31 }, 56, 9, 61, 17, 0, 0, 4
    },
};

/*
 * AttackRecord (0x10 bytes), in initializer order
 *   name, category, element, field_06[10]
 *
 * The battle action view starts at category, four bytes after name.
 * Battle copies field_06[0] through [7] into the action packet header.
 *   [0] targeting code, [1] primary operation, [2] primary effect, [3] hit or amount rule,
 *   [4] secondary path, [5] secondary operation, [6] secondary effect, [7] secondary test.
 * The last two bytes stay outside this header.
 */
AttackRecord g_attack_table[] = {
    /* 0: - */ { (char *)g_resident_names.dash_attack, 255, 255, { 255, 255, 255, 255, 255, 255, 255, 255, 0, 0 } },
    /* 1: Thrust */ { (char *)s_atk_thrust, 0, 15, { 1, 1, 1, 1, 12, 9, 255, 10, 0, 0 } },
    /* 2: Peck */ { (char *)s_atk_peck, 0, 15, { 1, 1, 1, 1, 12, 9, 255, 10, 0, 0 } },
    /* 3: Pierce */ { (char *)s_atk_pierce, 0, 15, { 1, 1, 1, 1, 12, 9, 255, 10, 0, 0 } },
    /* 4: Slash */ { (char *)s_atk_slash, 0, 15, { 1, 1, 1, 1, 12, 9, 255, 10, 0, 0 } },
    /* 5: Cleave */ { (char *)s_atk_cleave, 0, 15, { 1, 1, 1, 1, 12, 9, 255, 10, 0, 0 } },
    /* 6: Rend */ { (char *)s_atk_rend, 0, 15, { 1, 1, 1, 1, 12, 9, 255, 10, 0, 0 } },
    /* 7: Claw */ { (char *)s_atk_claw, 0, 15, { 1, 1, 1, 1, 12, 9, 255, 10, 0, 0 } },
    /* 8: Bite */ { (char *)s_atk_bite, 0, 15, { 1, 1, 1, 1, 12, 9, 255, 10, 0, 0 } },
    /* 9: Strike */ { (char *)s_atk_strike, 0, 15, { 1, 1, 1, 1, 12, 9, 255, 10, 0, 0 } },
    /* 10: Crush */ { (char *)s_atk_crush, 0, 15, { 1, 1, 1, 1, 12, 9, 255, 10, 0, 0 } },
    /* 11: Smash */ { (char *)s_atk_smash, 0, 15, { 1, 1, 1, 1, 12, 9, 255, 10, 0, 0 } },
    /* 12: Lash */ { (char *)s_atk_lash, 0, 15, { 1, 1, 1, 1, 12, 9, 255, 10, 0, 0 } },
    /* 13: Pull Strings */ { (char *)s_atk_pull_strings, 0, 15, { 1, 1, 1, 1, 12, 9, 255, 10, 0, 0 } },
    /* 14: Shoot */ { (char *)s_atk_shoot, 1, 15, { 1, 1, 1, 1, 12, 9, 255, 10, 0, 0 } },
    /* 15: Take a Peek */ { (char *)s_atk_take_a_peek, 0, 0, { 0, 0, 0, 0, 255, 255, 255, 255, 0, 0 } },
    /* 16: Flip Over */ { (char *)s_atk_flip_over, 0, 0, { 0, 0, 0, 0, 255, 255, 255, 255, 0, 0 } },
    /* 17: Sonic Boom */ { (char *)s_atk_sonic_boom, 4, 0, { 1, 1, 1, 1, 11, 1, 5, 2, 0, 0 } },
    /* 18: Wind Shot */ { (char *)s_atk_wind_shot, 4, 1, { 1, 1, 1, 1, 255, 255, 255, 255, 0, 0 } },
    /* 19: Thunder Arrow */ { (char *)s_atk_thunder_arrow, 4, 1, { 1, 1, 1, 1, 255, 255, 255, 255, 0, 0 } },
    /* 20: Wind Storm */ { (char *)s_atk_wind_storm, 4, 1, { 2, 1, 10, 1, 255, 255, 255, 255, 0, 0 } },
    /* 21: Mesmerize */ { (char *)s_atk_mesmerize, 4, 6, { 3, 1, 1, 1, 8, 4, 255, 4, 0, 0 } },
    /* 22: Life Drain */ { (char *)s_atk_life_drain, 4, 6, { 1, 1, 1, 1, 11, 2, 6, 5, 0, 0 } },
    /* 23: Throw a Kiss */ { (char *)s_atk_throw_a_kiss, 4, 0, { 9, 2, 3, 2, 8, 5, 255, 2, 0, 0 } },
    /* 24: Throw a Kiss */ { (char *)s_atk_throw_a_kiss, 4, 0, { 10, 1, 3, 1, 8, 6, 255, 5, 0, 0 } },
    /* 25: Gaze of Terror */ { (char *)s_atk_gaze_of_terror, 4, 0, { 4, 3, 0, 3, 255, 255, 255, 255, 0, 0 } },
    /* 26: Pumpkin Smash */ { (char *)s_atk_pumpkin_smash, 4, 0, { 1, 1, 4, 1, 255, 255, 255, 255, 0, 0 } },
    /* 27: Pumpkin Shower */ { (char *)s_atk_pumpkin_shower, 4, 0, { 5, 1, 4, 1, 11, 1, 9, 2, 0, 0 } },
    /* 28: Banish */ { (char *)s_atk_banish, 4, 5, { 1, 1, 1, 1, 8, 7, 255, 6, 0, 0 } },
    /* 29: Jihad */ { (char *)s_atk_jihad, 4, 5, { 2, 1, 1, 1, 8, 7, 255, 6, 0, 0 } },
    /* 30: Magic Missile */ { (char *)s_atk_magic_missile, 4, 5, { 1, 1, 1, 1, 8, 7, 255, 6, 0, 0 } },
    /* 31: Abyss */ { (char *)s_atk_abyss, 4, 6, { 1, 1, 1, 1, 8, 4, 255, 4, 0, 0 } },
    /* 32: Lightning Breath */ { (char *)s_atk_lightning_breath, 5, 1, { 3, 1, 1, 1, 255, 255, 255, 255, 0, 0 } },
    /* 33: Fire Breath */ { (char *)s_atk_fire_breath, 5, 2, { 3, 1, 1, 1, 255, 255, 255, 255, 0, 0 } },
    /* 34: Acid Breath */ { (char *)s_atk_acid_breath, 5, 3, { 3, 1, 1, 1, 255, 255, 255, 255, 0, 0 } },
    /* 35: Breath of Cold */ { (char *)s_atk_breath_of_cold, 5, 4, { 3, 1, 1, 1, 255, 255, 255, 255, 0, 0 } },
    /* 36: Sacred Breath */ { (char *)s_atk_sacred_breath, 5, 5, { 3, 1, 1, 1, 8, 7, 255, 6, 0, 0 } },
    /* 37: Rotten Breath */ { (char *)s_atk_rotten_breath, 5, 6, { 3, 1, 1, 1, 255, 255, 255, 255, 0, 0 } },
    /* 38: Petrify */ { (char *)s_atk_petrify, 5, 0, { 3, 1, 1, 1, 8, 3, 255, 4, 0, 0 } },
    /* 39: Radiant Gale */ { (char *)s_atk_radiant_gale, 5, 1, { 6, 1, 1, 1, 8, 8, 255, 4, 0, 0 } },
    /* 40: Crimson Note */ { (char *)s_atk_crimson_note, 5, 2, { 6, 1, 1, 1, 8, 6, 255, 4, 0, 0 } },
    /* 41: Earthquake */ { (char *)s_atk_earthquake, 5, 3, { 6, 1, 1, 1, 8, 6, 255, 5, 0, 0 } },
    /* 42: Clear Disaster */ { (char *)s_atk_clear_disaster, 5, 4, { 6, 1, 1, 1, 8, 4, 255, 4, 0, 0 } },
    /* 43: Divine Ray */ { (char *)s_atk_divine_ray, 5, 5, { 6, 1, 1, 1, 8, 7, 255, 6, 0, 0 } },
    /* 44: Evil Dead */ { (char *)s_atk_evil_dead, 5, 6, { 6, 1, 1, 1, 8, 4, 255, 4, 0, 0 } },
    /* 45: (blank) */ { (char *)g_resident_names.blank_empty, 3, 8, { 0, 0, 0, 0, 255, 255, 255, 255, 0, 0 } },
    /* 46: (blank) */ { (char *)g_resident_names.blank_empty, 3, 8, { 0, 0, 0, 0, 255, 255, 255, 255, 0, 0 } },
    /* 47: (blank) */ { (char *)g_resident_names.blank_empty, 3, 8, { 0, 0, 0, 0, 255, 255, 255, 255, 0, 0 } },
    /* 48: (blank) */ { (char *)g_resident_names.blank_empty, 3, 8, { 0, 0, 0, 0, 255, 255, 255, 255, 0, 0 } },
    /* 49: Evocation */ { (char *)s_atk_evocation, 3, 8, { 0, 1, 0, 0, 255, 255, 255, 255, 0, 0 } },
    /* 50: Ninja Art */ { (char *)s_atk_ninja_art, 3, 8, { 0, 1, 0, 0, 255, 255, 255, 255, 0, 0 } },
    /* 51: (blank) */ { (char *)g_resident_names.blank_empty, 3, 1, { 0, 0, 0, 0, 255, 255, 255, 255, 0, 0 } },
    /* 52: (blank) */ { (char *)g_resident_names.blank_empty, 3, 5, { 0, 0, 0, 0, 255, 255, 255, 255, 0, 0 } },
    /* 53: (blank) */ { (char *)g_resident_names.blank_empty, 3, 5, { 0, 0, 0, 0, 255, 255, 255, 255, 0, 0 } },
    /* 54: (blank) */ { (char *)g_resident_names.blank_empty, 3, 6, { 0, 0, 0, 0, 255, 255, 255, 255, 0, 0 } },
    /* 55: Lightning */ { (char *)s_atk_lightning, 3, 1, { 1, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 56: Lightning */ { (char *)s_atk_lightning, 3, 1, { 3, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 57: Thunder Flare */ { (char *)s_atk_thunder_flare, 3, 1, { 3, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 58: Thunder Flare */ { (char *)s_atk_thunder_flare, 3, 1, { 6, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 59: Shock Bolt */ { (char *)s_atk_shock_bolt, 3, 1, { 1, 8, 0, 8, 255, 255, 255, 255, 0, 0 } },
    /* 60: Thunderbird */ { (char *)s_atk_thunderbird, 3, 1, { 5, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 61: Thunderbird */ { (char *)s_atk_thunderbird, 3, 1, { 5, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 62: Thunderbird */ { (char *)s_atk_thunderbird, 3, 1, { 5, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 63: Fireball */ { (char *)s_atk_fireball, 3, 2, { 1, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 64: Fireball */ { (char *)s_atk_fireball, 3, 2, { 3, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 65: Fire Storm */ { (char *)s_atk_fire_storm, 3, 2, { 3, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 66: Fire Storm */ { (char *)s_atk_fire_storm, 3, 2, { 6, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 67: Ray of Paralysis */ { (char *)s_atk_ray_of_paralysis, 3, 2, { 1, 8, 0, 8, 255, 255, 255, 255, 0, 0 } },
    /* 68: Salamander */ { (char *)s_atk_salamander, 3, 2, { 5, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 69: Salamander */ { (char *)s_atk_salamander, 3, 2, { 5, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 70: Salamander */ { (char *)s_atk_salamander, 3, 2, { 5, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 71: Acid Vapor */ { (char *)s_atk_acid_vapor, 3, 3, { 1, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 72: Acid Vapor */ { (char *)s_atk_acid_vapor, 3, 3, { 3, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 73: Crag Press */ { (char *)s_atk_crag_press, 3, 3, { 3, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 74: Crag Press */ { (char *)s_atk_crag_press, 3, 3, { 6, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 75: Poison Cloud */ { (char *)s_atk_poison_cloud, 3, 3, { 1, 10, 0, 8, 255, 255, 255, 255, 0, 0 } },
    /* 76: Gnome */ { (char *)s_atk_gnome, 3, 3, { 5, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 77: Gnome */ { (char *)s_atk_gnome, 3, 3, { 5, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 78: Gnome */ { (char *)s_atk_gnome, 3, 3, { 5, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 79: Ice Blast */ { (char *)s_atk_ice_blast, 3, 4, { 1, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 80: Ice Blast */ { (char *)s_atk_ice_blast, 3, 4, { 3, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 81: Ice Field */ { (char *)s_atk_ice_field, 3, 4, { 3, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 82: Ice Field */ { (char *)s_atk_ice_field, 3, 4, { 6, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 83: Slumber Mist */ { (char *)s_atk_slumber_mist, 3, 4, { 1, 4, 0, 8, 255, 255, 255, 255, 0, 0 } },
    /* 84: Fenrir */ { (char *)s_atk_fenrir, 3, 4, { 5, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 85: Fenrir */ { (char *)s_atk_fenrir, 3, 4, { 5, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 86: Fenrir */ { (char *)s_atk_fenrir, 3, 4, { 5, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 87: Healing */ { (char *)s_atk_healing, 3, 5, { 1, 2, 0, 9, 255, 255, 255, 255, 0, 0 } },
    /* 88: Healing */ { (char *)s_atk_healing, 3, 5, { 3, 2, 0, 9, 8, 11, 255, 5, 0, 0 } },
    /* 89: Healing Plus */ { (char *)s_atk_healing_plus, 3, 5, { 3, 2, 0, 9, 255, 255, 255, 255, 0, 0 } },
    /* 90: Healing Plus */ { (char *)s_atk_healing_plus, 3, 5, { 3, 2, 0, 9, 8, 11, 255, 5, 0, 0 } },
    /* 91: Word of Pain */ { (char *)s_atk_word_of_pain, 3, 6, { 1, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 92: Word of Pain */ { (char *)s_atk_word_of_pain, 3, 6, { 3, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 93: Dark Quest */ { (char *)s_atk_dark_quest, 3, 6, { 3, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 94: Dark Quest */ { (char *)s_atk_dark_quest, 3, 6, { 6, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 95: Nightmare */ { (char *)s_atk_nightmare, 3, 6, { 1, 4, 0, 8, 255, 255, 255, 255, 0, 0 } },
    /* 96: Dark Lore */ { (char *)s_atk_dark_lore, 3, 6, { 5, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 97: Dark Lore */ { (char *)s_atk_dark_lore, 3, 6, { 5, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 98: Dark Lore */ { (char *)s_atk_dark_lore, 3, 6, { 5, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 99: Tempest */ { (char *)s_atk_tempest, 3, 7, { 2, 1, 2, 1, 255, 255, 255, 255, 0, 0 } },
    /* 100: Annihilation */ { (char *)s_atk_annihilation, 3, 7, { 2, 1, 2, 1, 255, 255, 255, 255, 0, 0 } },
    /* 101: Meteor Strike */ { (char *)s_atk_meteor_strike, 3, 7, { 2, 1, 2, 1, 255, 255, 255, 255, 0, 0 } },
    /* 102: White Mute */ { (char *)s_atk_white_mute, 3, 7, { 2, 1, 2, 1, 255, 255, 255, 255, 0, 0 } },
    /* 103: Ionosphere */ { (char *)s_atk_ionosphere, 3, 9, { 1, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 104: Ionosphere */ { (char *)s_atk_ionosphere, 3, 9, { 3, 1, 1, 7, 8, 4, 255, 11, 0, 0 } },
    /* 105: Atmosphere */ { (char *)s_atk_atmosphere, 3, 9, { 3, 1, 1, 7, 8, 4, 255, 4, 0, 0 } },
    /* 106: Atmosphere */ { (char *)s_atk_atmosphere, 3, 9, { 6, 1, 1, 7, 8, 4, 255, 4, 0, 0 } },
    /* 107: Deep Sleep */ { (char *)s_atk_deep_sleep, 3, 9, { 1, 4, 0, 7, 255, 255, 255, 255, 0, 0 } },
    /* 108: Deep Sleep */ { (char *)s_atk_deep_sleep, 3, 9, { 3, 4, 0, 7, 255, 255, 255, 255, 0, 0 } },
    /* 109: Deep Sleep */ { (char *)s_atk_deep_sleep, 3, 9, { 6, 4, 0, 7, 255, 255, 255, 255, 0, 0 } },
    /* 110: Plasma Ball */ { (char *)s_atk_plasma_ball, 3, 10, { 1, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 111: Plasma Ball */ { (char *)s_atk_plasma_ball, 3, 10, { 3, 1, 1, 7, 8, 8, 255, 11, 0, 0 } },
    /* 112: Plasma Storm */ { (char *)s_atk_plasma_storm, 3, 10, { 3, 1, 1, 7, 8, 8, 255, 4, 0, 0 } },
    /* 113: Plasma Storm */ { (char *)s_atk_plasma_storm, 3, 10, { 6, 1, 1, 7, 8, 8, 255, 4, 0, 0 } },
    /* 114: Bind Flare */ { (char *)s_atk_bind_flare, 3, 10, { 1, 8, 0, 7, 255, 255, 255, 255, 0, 0 } },
    /* 115: Bind Flare */ { (char *)s_atk_bind_flare, 3, 10, { 3, 8, 0, 7, 255, 255, 255, 255, 0, 0 } },
    /* 116: Bind Flare */ { (char *)s_atk_bind_flare, 3, 10, { 6, 8, 0, 7, 255, 255, 255, 255, 0, 0 } },
    /* 117: Lava Shot */ { (char *)s_atk_lava_shot, 3, 11, { 1, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 118: Lava Shot */ { (char *)s_atk_lava_shot, 3, 11, { 3, 1, 1, 7, 8, 8, 255, 11, 0, 0 } },
    /* 119: Lava Flow */ { (char *)s_atk_lava_flow, 3, 11, { 3, 1, 1, 7, 8, 8, 255, 4, 0, 0 } },
    /* 120: Lava Flow */ { (char *)s_atk_lava_flow, 3, 11, { 6, 1, 1, 7, 8, 8, 255, 4, 0, 0 } },
    /* 121: Poison Plant */ { (char *)s_atk_poison_plant, 3, 11, { 1, 8, 0, 7, 255, 255, 255, 255, 0, 0 } },
    /* 122: Poison Plant */ { (char *)s_atk_poison_plant, 3, 11, { 3, 8, 0, 7, 255, 255, 255, 255, 0, 0 } },
    /* 123: Poison Plant */ { (char *)s_atk_poison_plant, 3, 11, { 6, 8, 0, 7, 255, 255, 255, 255, 0, 0 } },
    /* 124: Clay Assault */ { (char *)s_atk_clay_assault, 3, 12, { 1, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 125: Clay Assault */ { (char *)s_atk_clay_assault, 3, 12, { 3, 1, 1, 7, 8, 10, 255, 11, 0, 0 } },
    /* 126: Blue Spiral */ { (char *)s_atk_blue_spiral, 3, 12, { 3, 1, 1, 7, 8, 10, 255, 4, 0, 0 } },
    /* 127: Blue Spiral */ { (char *)s_atk_blue_spiral, 3, 12, { 6, 1, 1, 7, 8, 10, 255, 4, 0, 0 } },
    /* 128: Poison Lime */ { (char *)s_atk_poison_lime, 3, 12, { 1, 10, 0, 7, 255, 255, 255, 255, 0, 0 } },
    /* 129: Poison Lime */ { (char *)s_atk_poison_lime, 3, 12, { 3, 10, 0, 7, 255, 255, 255, 255, 0, 0 } },
    /* 130: Poison Lime */ { (char *)s_atk_poison_lime, 3, 12, { 6, 10, 0, 7, 255, 255, 255, 255, 0, 0 } },
    /* 131: Infest */ { (char *)s_atk_infest, 3, 13, { 1, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 132: Infest */ { (char *)s_atk_infest, 3, 13, { 3, 1, 1, 7, 8, 4, 255, 11, 0, 0 } },
    /* 133: Inferno */ { (char *)s_atk_inferno, 3, 13, { 3, 1, 1, 7, 8, 4, 255, 4, 0, 0 } },
    /* 134: Inferno */ { (char *)s_atk_inferno, 3, 13, { 6, 1, 1, 7, 8, 4, 255, 4, 0, 0 } },
    /* 135: Black Breeze */ { (char *)s_atk_black_breeze, 3, 13, { 1, 4, 0, 7, 255, 255, 255, 255, 0, 0 } },
    /* 136: Black Breeze */ { (char *)s_atk_black_breeze, 3, 13, { 3, 4, 0, 7, 255, 255, 255, 255, 0, 0 } },
    /* 137: Black Breeze */ { (char *)s_atk_black_breeze, 3, 13, { 6, 4, 0, 7, 255, 255, 255, 255, 0, 0 } },
    /* 138: Dark Blaze */ { (char *)s_atk_dark_blaze, 3, 14, { 1, 1, 1, 7, 255, 255, 255, 255, 0, 0 } },
    /* 139: Dark Blaze */ { (char *)s_atk_dark_blaze, 3, 14, { 3, 1, 1, 7, 8, 6, 255, 11, 0, 0 } },
    /* 140: Dark Flame */ { (char *)s_atk_dark_flame, 3, 14, { 3, 1, 1, 7, 8, 6, 255, 4, 0, 0 } },
    /* 141: Dark Flame */ { (char *)s_atk_dark_flame, 3, 14, { 6, 1, 1, 7, 8, 6, 255, 4, 0, 0 } },
    /* 142: Doom */ { (char *)s_atk_doom, 3, 14, { 1, 10, 0, 7, 255, 255, 255, 255, 0, 0 } },
    /* 143: Doom */ { (char *)s_atk_doom, 3, 14, { 3, 10, 0, 7, 255, 255, 255, 255, 0, 0 } },
    /* 144: Doom */ { (char *)s_atk_doom, 3, 14, { 6, 10, 0, 7, 255, 255, 255, 255, 0, 0 } },
    /* 145: (blank) */ { (char *)g_resident_names.blank_empty, 4, 8, { 0, 0, 0, 0, 255, 255, 255, 255, 0, 0 } },
    /* 146: Sonic Blast */ { (char *)s_atk_sonic_blast, 4, 0, { 1, 1, 1, 1, 255, 255, 255, 255, 0, 0 } },
    /* 147: Wind Blast */ { (char *)s_atk_wind_blast, 4, 1, { 1, 1, 1, 1, 255, 255, 255, 255, 0, 0 } },
    /* 148: Fire Blast */ { (char *)s_atk_fire_blast, 4, 2, { 1, 1, 1, 1, 255, 255, 255, 255, 0, 0 } },
    /* 149: Earth Blast */ { (char *)s_atk_earth_blast, 4, 3, { 1, 1, 1, 1, 255, 255, 255, 255, 0, 0 } },
    /* 150: Aqua Blast */ { (char *)s_atk_aqua_blast, 4, 4, { 1, 1, 1, 1, 255, 255, 255, 255, 0, 0 } },
    /* 151: Holy Blast */ { (char *)s_atk_holy_blast, 4, 5, { 1, 1, 1, 1, 255, 255, 255, 255, 0, 0 } },
    /* 152: Dark Blast */ { (char *)s_atk_dark_blast, 4, 6, { 1, 1, 1, 1, 255, 255, 255, 255, 0, 0 } },
    /* 153: Sonic Blade */ { (char *)s_atk_sonic_blade, 4, 0, { 1, 1, 1, 1, 255, 255, 255, 255, 0, 0 } },
    /* 154: Ignis Fatuus */ { (char *)s_atk_ignis_fatuus, 3, 5, { 5, 1, 1, 7, 8, 7, 255, 6, 0, 0 } },
    /* 155: Ignis Fatuus */ { (char *)s_atk_ignis_fatuus, 3, 5, { 5, 1, 1, 7, 8, 7, 255, 6, 0, 0 } },
    /* 156: Ignis Fatuus */ { (char *)s_atk_ignis_fatuus, 3, 5, { 5, 1, 1, 7, 8, 7, 255, 6, 0, 0 } },
    /* 157: Mirage Slash */ { (char *)s_atk_mirage_slash, 0, 0, { 1, 1, 7, 1, 255, 255, 255, 255, 0, 0 } },
    /* 158: Fatal Dance */ { (char *)s_atk_fatal_dance, 0, 0, { 1, 1, 7, 1, 255, 255, 255, 255, 0, 0 } },
};
