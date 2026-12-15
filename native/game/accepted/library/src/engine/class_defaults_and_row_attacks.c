/*
 * Class identity, default equipment and formation attacks.
 *
 * These lookups read g_class_records and the six byte icon rows in g_class_sprite_table.
 * For the low bytes of the two class IDs, a primary row whose related_class_id
 * matches the secondary ID takes priority. Otherwise the secondary row supplies the field.
 * The icon and middle attack name have additional rules below.
 *
 * To change a loadout, edit the four equipment halfwords at +0x2E through +0x34. To change
 * attacks, edit ID and count pairs starting at +0x37, +0x39 and +0x3B. Only
 * class_get_row_attack_id and class_get_row_attack_count here retry a field of 0xFF. Check
 * the three name queries separately when using that value.
 */

#include "game/character_record.h"
#include "game/class_sprite_table.h"
#include "game/class_field_lookups.h"
#include "game/equipment_data.h"

/* === Class identity and leadership === */

/*
 * Return the selected body code at +0x05. Character initialization maps code 3 to gender 0
 * and code 4 to a random bit, and copies other codes.
 */
u8 class_get_body_code(int primary_class_id, int secondary_class_id)
{
    int primary_class = primary_class_id & 0xFF;
    int alternate_class = secondary_class_id & 0xFF;

    if (g_class_records[primary_class].related_class_id == alternate_class) {
        return g_class_records[primary_class].body_code;
    }

    return g_class_records[alternate_class].body_code;
}

/*
 * Return leadership at +0x06. The squad leader check accepts nonzero values while the
 * legion command check requires 2.
 */
u8 class_get_leadership(int primary_class_id, int secondary_class_id)
{
    int primary_class = primary_class_id & 0xFF;
    int alternate_class = secondary_class_id & 0xFF;

    if (g_class_records[primary_class].related_class_id == alternate_class) {
        return g_class_records[primary_class].leadership;
    }

    return g_class_records[alternate_class].leadership;
}

/*
 * Return an icon index from 0 to 63. The secondary class supplies the icon unless the
 * primary both sets bit 0x80 in its icon row and relates to the secondary.
 */
int class_get_icon_index(int primary_class_id, int secondary_class_id)
{
    int primary_class;

    primary_class = primary_class_id & 0xFF;
    if ((g_class_sprite_table[primary_class].flags & 0x80) != 0) {
        if (g_class_records[primary_class].related_class_id == (secondary_class_id & 0xFF)) {
            secondary_class_id = primary_class_id;
        }
    }

    /* Only the low six bits of byte zero select the icon. Bit 0x40 drops out too. */
    return g_class_sprite_table[secondary_class_id & 0xFF].flags & 0x3F;
}

/* === Default equipment by slot === */

/*
 * Return the selected class's slot 0 item at +0x2E, widened from u16. A zero default
 * leaves an empty slot empty in character_get_slot_equipment.
 */
u32 class_get_default_equipment_slot_0(s32 primary_class_id, s32 secondary_class_id)
{
    int primary_class = primary_class_id & 0xFF;
    int alternate_class = secondary_class_id & 0xFF;

    if (g_class_records[primary_class].related_class_id == alternate_class) {
        return g_class_records[primary_class].default_equipment_slot_0;
    }

    return g_class_records[alternate_class].default_equipment_slot_0;
}

/* Return the slot 1 equipment ID at +0x30 for the class pair, including zero. */
u32 class_get_default_equipment_slot_1(s32 primary_class_id, s32 secondary_class_id)
{
    int primary_class = primary_class_id & 0xFF;
    int alternate_class = secondary_class_id & 0xFF;

    if (g_class_records[primary_class].related_class_id == alternate_class) {
        return g_class_records[primary_class].default_equipment_slot_1;
    }

    return g_class_records[alternate_class].default_equipment_slot_1;
}

/* Return the slot 2 equipment ID at +0x32 for the class pair, including zero. */
u32 class_get_default_equipment_slot_2(s32 primary_class_id, s32 secondary_class_id)
{
    int primary_class = primary_class_id & 0xFF;
    int alternate_class = secondary_class_id & 0xFF;

    if (g_class_records[primary_class].related_class_id == alternate_class) {
        return g_class_records[primary_class].default_equipment_slot_2;
    }

    return g_class_records[alternate_class].default_equipment_slot_2;
}

/* Return the slot 3 equipment ID at +0x34 for the class pair, including zero. */
u32 class_get_default_equipment_slot_3(s32 primary_class_id, s32 secondary_class_id)
{
    int primary_class = primary_class_id & 0xFF;
    int alternate_class = secondary_class_id & 0xFF;

    if (g_class_records[primary_class].related_class_id == alternate_class) {
        return g_class_records[primary_class].default_equipment_slot_3;
    }

    return g_class_records[alternate_class].default_equipment_slot_3;
}

/* === Attack and class names === */

/* Return the name pointer for the selected class's raw front attack ID. */
char *class_get_front_row_attack_name(int primary_class_id, int secondary_class_id)
{
    int primary_class;
    int alternate_class;
    u8 attack_id;

    primary_class = primary_class_id & 0xFF;
    alternate_class = secondary_class_id & 0xFF;
    if (g_class_records[primary_class].related_class_id == alternate_class) {
        attack_id = g_class_records[primary_class].front_row_attack_id;
    } else {
        attack_id = g_class_records[alternate_class].front_row_attack_id;
    }

    /* Pass the byte directly to the attack table, even when it is 0xFF. */
    return attack_get_name(attack_id);
}

/*
 * Return the secondary class's middle attack name. The primary argument is unused, so this
 * can differ from the name for class_get_row_attack_id with row 1.
 */
char *class_get_middle_row_attack_name(int primary_class_id, int secondary_class_id)
{
    u8 attack_id;

    /* KMC barrier: preserves prologue sw $ra scheduling before index masking. */
    do {
        attack_id = g_class_records[secondary_class_id & 0xFF].middle_row_attack_id;
    } while (0);
    return attack_get_name(attack_id);
}

/* Return the name pointer for the selected class's rear attack without a fallback. */
char *class_get_rear_row_attack_name(int primary_class_id, int secondary_class_id)
{
    int primary_class;
    int alternate_class;
    u8 attack_id;

    primary_class = primary_class_id & 0xFF;
    alternate_class = secondary_class_id & 0xFF;
    if (g_class_records[primary_class].related_class_id == alternate_class) {
        attack_id = g_class_records[primary_class].rear_row_attack_id;
    } else {
        attack_id = g_class_records[alternate_class].rear_row_attack_id;
    }

    return attack_get_name(attack_id);
}

/* Return the name from the class selected by the character's two class IDs. */
const u8 *class_get_name(s32 primary_class_id, s32 secondary_class_id)
{
    int primary_class = primary_class_id & 0xFF;
    int alternate_class = secondary_class_id & 0xFF;

    if (g_class_records[primary_class].related_class_id == alternate_class) {
        return g_class_records[primary_class].name_ptr;
    }

    return g_class_records[alternate_class].name_ptr;
}

/* === Formation queries with secondary fallback === */

/*
 * Return the attack ID for the low byte of row_index. Zero selects front, one selects
 * middle and all other values select rear. On 0xFF read the same field once from the
 * secondary class, which can itself return 0xFF.
 */
int class_get_row_attack_id(int primary_class_id, int secondary_class_id, int row_index)
{
    int selected_class = primary_class_id;
    int alternate_class = secondary_class_id & 0xFF;
    int attack_id;

    if (g_class_records[selected_class & 0xFF].related_class_id != alternate_class) {
        selected_class = secondary_class_id;
    }

    row_index &= 0xFF;
    if (row_index == 0) {
        /* On an unrelated pair the selected row already is the fallback row. */
        attack_id = g_class_records[selected_class & 0xFF].front_row_attack_id;
        return (attack_id == 0xFF) ? g_class_records[alternate_class].front_row_attack_id : attack_id;
    } else if (row_index == 1) {
        /* A related primary's middle ID wins here unless it is 0xFF. */
        attack_id = g_class_records[selected_class & 0xFF].middle_row_attack_id;
        return (attack_id == 0xFF) ? g_class_records[alternate_class].middle_row_attack_id : attack_id;
    } else {
        attack_id = g_class_records[selected_class & 0xFF].rear_row_attack_id;
        return (attack_id == 0xFF) ? g_class_records[alternate_class].rear_row_attack_id : attack_id;
    }
}

/*
 * Read the selected row's count for the supplied formation index. Only a
 * count of 0xFF triggers a retry on alternate_class. Zero is a valid result.
 */
static inline int lookup_row_attack_count(int selected_class, int alternate_class, int row_index)
{
    int attack_count;

    if (row_index == 0) {
        attack_count = g_class_records[selected_class & 0xFF].front_row_attack_count;
        return (attack_count == 0xFF) ? g_class_records[alternate_class].front_row_attack_count : attack_count;
    } else if (row_index == 1) {
        attack_count = g_class_records[selected_class & 0xFF].middle_row_attack_count;
        return (attack_count == 0xFF) ? g_class_records[alternate_class].middle_row_attack_count : attack_count;
    } else {
        attack_count = g_class_records[selected_class & 0xFF].rear_row_attack_count;
        return (attack_count == 0xFF) ? g_class_records[alternate_class].rear_row_attack_count : attack_count;
    }
}

/*
 * Return the class pair's attack count for row byte 0, 1 or any other value (front, middle
 * or rear). Resolve the count independently of the attack ID.
 */
s32 class_get_row_attack_count(s32 primary_class_id, s32 secondary_class_id, s32 row_index)
{
    int selected_class = primary_class_id;
    int alternate_class = secondary_class_id & 0xFF;

    if (g_class_records[selected_class & 0xFF].related_class_id != alternate_class) {
        selected_class = secondary_class_id;
    }

    /* A primary can supply the ID while the secondary supplies the count, or vice versa. */
    return lookup_row_attack_count(selected_class, alternate_class, row_index & 0xFF);
}
