/*
 * Class data for army organization, character creation and battle calculations.
 *
 * Each query reads a 0x48 byte CharacterClassRecord at CLASS_TABLE. Take the low byte of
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

/* The lookup uses the fixed class table address in this unit. */
#define CLASS_TABLE ((CharacterClassRecord *)0x80187C14)

/*
 * Masking narrows each argument without checking table bounds. A secondary ID of zero
 * still participates in the comparison.
 */
/* Keep separate returns so KMC can load each field in the branch that selects it. */
#define RETURN_CLASS_FIELD(primary_id, secondary_id, field) \
    CharacterClassRecord *classes = CLASS_TABLE; \
    int primary = (primary_id) & 0xFF; \
    int alternate = (secondary_id) & 0xFF; \
    if (classes[primary].related_class_id == alternate) { \
        return classes[primary].field; \
    } \
    return classes[alternate].field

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

    related_class = CLASS_TABLE[primary_class_id & 0xFF].related_class_id;
    alternate_class = secondary_class_id & 0xFF;
    if (related_class != alternate_class) {
        entry_offset = alternate_class * sizeof(CharacterClassRecord);
    } else {
        /* Here related_class equals alternate_class, so both paths reach the same row. */
        entry_offset = related_class * sizeof(CharacterClassRecord);
    }

    return ((CharacterClassRecord *)(entry_offset + 0x80187C14))->middle_row_attack_id;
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
