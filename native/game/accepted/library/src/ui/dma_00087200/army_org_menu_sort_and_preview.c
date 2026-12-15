/*
 * Army organization menu shortcuts, selection help, sorting and sprite
 * previews share g_army_org_workspace. MenuAssets reads the sort selector
 * at 0x9D, shortcut flags at 0xA0 and class ID at 0x5E9. Inventory views
 * use halfword row indices at 0x1BEE and a byte count at 0x1DED.
 *
 * Roster sorting exchanges IDs in the order arrays. Inventory sorting
 * exchanges stock records at the indexed rows. Keep new keys within the
 * MenuList encoding in army_org_unpack_workspace and func_000c1d68.
 * Roster keys have four value bits, inventory keys three. Both lists
 * test the first key before checking the inclusive last index.
 */
#include "common/bcopy.h"
#include "game/army_org.h"
#include "game/army_org_inventory_menu.h"
#include "game/army_org_menu_list.h"
#include "game/army_org_selection_list.h"
#include "game/army_org_selection_message.h"
#include "game/army_org_sprite_preview.h"
#include "game/army_org_window.h"
#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/character_equipment_preview.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"
#include "game/class_sprite.h"
#include "game/equipment_data.h"

typedef struct SortName {
    u8 reserved[7];
    u8 key;
} SortName;

/* Both banks store the sorting key in the last byte of each eight-byte label. */
typedef struct {
    SortName *equipment;
    SortName *items;
} SortNames;

typedef struct {
    u8 reserved_00[0x20];
    u16 *palette_20, *palette_24, *palette_28;
    u8 reserved_2C[0x48 - 0x2C];
    u16 *warm, *dark;
    u8 reserved_50[0x68 - 0x50];
    void *resources[2];
    u16 *pixels[2];
    u8 reserved_78[0x9D - 0x78];
    u8 sort_index;
    u8 reserved_9E[2];
    u8 flags;
    u8 reserved_A1[0x5E9 - 0xA1];
    u8 class_id;
    u8 reserved_5EA[0x1E24 - 0x5EA];
    SortNames *sort_names;
} MenuAssets;

#define MENU_ASSETS ((MenuAssets *)g_army_org_workspace)

typedef float f32;

extern u8 D_800E9C0A[];
extern const ItemRecord D_8018E6CC[];
extern s32 D_801939DC[];
extern u8 g_character_roster_order[];

u8 *army_org_find_last_occupied_window(void);
u8 class_get_leadership(s32 primary, s32 secondary);
void army_org_get_character_class_ids(s32 table, s32 character, u8 *primary, u8 *secondary);
u16 army_org_calc_preview_physical_defense(u8 table_mode, u8 character);
u16 army_org_calc_preview_magic_defense(u8 table_mode, u8 character);
s32 army_org_calc_member_row_attack_total(ArmyOrgSquad *squad, u8 member, u8 row);
void *resource_free(void *resource);
u16 army_org_count_soldiers_from_hp(u8 member);

/* Soldier previews use classes (1, 1), no weapon and a count derived from group HP. */
#define READ_SOLDIER_PREVIEW(member_id, out_secondary, out_primary, out_weapon, out_count,   \
                             out_status)                                                     \
    do {                                                                                     \
        (out_secondary) = 1;                                                                 \
        (out_primary) = 1;                                                                   \
        (out_weapon) = 0;                                                                    \
        (out_count) = army_org_count_soldiers_from_hp((u8)(member_id));                                        \
        (out_status) =                                                                       \
            g_player_soldier_pool.status_flags[(member_id) - ARMY_ORG_SOLDIER_MEMBER_START]; \
    } while (0)

/* === Menu shortcuts === */
/*
 * Return 1 for mask 0x10 when byte 0x0E of D_800E9C0A is clear, the
 * window is absent or type zero, and menu flag 0x80 is clear.
 */
s32 army_org_check_menu_input_mask_0x10(void) {
    s32 pressed = 0;
    if (D_800E9C0A[0xE] == 0) {
        ArmyOrgWindow *window = (ArmyOrgWindow *)army_org_find_last_occupied_window();
        if ((window == 0 || window->type == 0) &&
            (D_800E79B0 & 0x10) && !(MENU_ASSETS->flags & 0x80)) {
            pressed = 1;
        }
    }
    return pressed;
}

/* Test either bit of 0x2020 under the same window and flag rules, using byte 0x0D. */
s32 army_org_check_menu_input_mask_0x2020(void) {
    s32 pressed = 0;
    if (D_800E9C0A[0xD] == 0) {
        ArmyOrgWindow *window = (ArmyOrgWindow *)army_org_find_last_occupied_window();
        if ((window == 0 || window->type == 0) &&
            (D_800E79B0 & 0x2020) && !(MENU_ASSETS->flags & 0x80)) {
            pressed = 1;
        }
    }
    return pressed;
}

/* === Palette conversion === */
/* Select source pointers at 0x24, 0x28 and 0x20 in that order for banks 0 to 2. */
static inline u16 *select_palette(s32 bank)
{
    if (bank != 1) {
        if (bank == 0) return MENU_ASSETS->palette_24;
    } else {
        return MENU_ASSETS->palette_28;
    }
    return MENU_ASSETS->palette_20;
}

/* Write three consecutive 256 entry banks to each of the warm and dark buffers. */
void army_org_build_warm_and_dark_palettes(void)
{
    s32 bank;
    u32 index;
    u16 *warm = MENU_ASSETS->warm;
    u16 *dark = MENU_ASSETS->dark;
    u16 *source;

    for (bank = 0; (u32)bank < 3; bank++) {
        source = select_palette(bank);
        for (index = 0; index < 256; index++) {
            u16 pixel = *source++;
            u16 first, second;
            /* Copy entries with a clear low bit or all three color channels zero. */
            if (!(pixel & 1) || !(pixel & 0xFFFE)) {
                first = second = pixel;
            } else {
                u32 bits = pixel & 0xFFFF;
                /* Weight the five bit channels in shift order and add 0.5 before truncation. */
                float light = (float)(s32)(bits >> 11) * 0.59f +
                    (float)(s32)((bits >> 6) & 31) * 0.3f +
                    (float)(s32)((bits >> 1) & 31) * 0.11f + 0.5f;
                u16 red, green, blue;
                if (light > 31.0f) light = 31.0f;
                red = (u32)light;
                green = (u32)light;
                /* Warm retains 80 percent blue. Dark halves the intensity in every channel. */
                blue = (u32)(light * 0.8f);
                first = (red << 11) | (green << 6) | (blue << 1) | (pixel & 1);
                red = (u32)(light * 0.5f);
                second = (red << 11) | (red << 6) | (red << 1) | (pixel & 1);
            }
            *warm++ = first;
            *dark++ = second;
        }
    }
}

/* === Selection help and prices === */
/*
 * Return the message ID for selection using the active member, squad or
 * class. Some messages also stage values in D_801939DC. Other cases leave
 * those arguments untouched. Unhandled selections return 0x30000.
 */
s32 army_org_get_selection_message(u8 selection)
{
    u8 primary, secondary, member;
    u8 class_id;
    u16 equipment;
    u16 squad_index;
    s32 index;
    s32 count;
    u8 member_class;
    s32 result;

    switch (selection) {
    /* Use secondary class for a character, or class 1 for ID zero and soldiers. */
    case 1:
        member = (u8)((ArmyOrgSelection *)g_army_org_workspace)->member;
        if ((member >= PLAYER_CHARACTER_TABLE_COUNT) | (member == 0)) {
            member_class = 1;
        } else {
            s16 secondary_id = (s8)g_player_character_records[member].record.secondary_class_id;
            member_class = secondary_id;
        }
        result = 0x160000 | member_class;
        break;
    case 2:
    case 3:
    case 4:
    case 5:
        member = (u8)((ArmyOrgSelection *)g_army_org_workspace)->member;
        /* Adding 0xFF and narrowing to a byte maps selections 2 to 5 onto slots 1 to 4. */
        result = 0x100000 | army_org_get_character_equipment(
            0, member < PLAYER_CHARACTER_TABLE_COUNT ? member : 0, (u8)(selection + 0xFF));
        break;
    case 6:
        squad_index = ((ArmyOrgSelection *)g_army_org_workspace)->squad;
        /* Use the current squad's field_1E unchanged as a message argument. */
        D_801939DC[0] = ARMY_ORG_WORKSPACE->squads[squad_index].field_1E;
        result = 0x15002E;
        break;
    case 8:
        army_org_get_character_class_ids(0, (u8)((ArmyOrgSelection *)g_army_org_workspace)->member,
                      &primary, &secondary);
        /* Leadership 2 selects 0x150005. All other values select 0x150004. */
        result = class_get_leadership(primary, secondary) == 2 ? 0x150005 : 0x150004;
        break;
    case 9:
    case 10:
    case 11:
    case 12:
    case 13:
    case 14:
    case 15:
    case 16:
    case 17:
    case 18:
        squad_index = ((ArmyOrgSelection *)g_army_org_workspace)->squad;
        /* Selections 9 to 18 address all ten item slots, including empty positions. */
        equipment = ARMY_ORG_WORKSPACE->squads[squad_index].items[selection - 9];
        if (equipment) {
            D_801939DC[0] = equipment;
            /* This is the listed price. The sale menu shifts it right by two per item. */
            D_801939DC[1] = ((ItemRecord *)D_8018E6CC)[equipment].price;
            result = 0x15002F;
        } else {
            result = 0x150026;
        }
        break;
    case 19:
        class_id = MENU_ASSETS->class_id;
        result = class_id ? (0x160000 | class_id) : 0x150048;
        break;
    case 20:
    case 21:
    case 22:
    case 23:
        class_id = MENU_ASSETS->class_id;
        count = 0;
        /*
         * Selections 20 to 23 count only nonzero class defaults. If the
         * ordinal is absent, equipment retains the final getter result.
         */
        for (index = 0; index < 4; index++) {
            equipment = g_army_org_default_equipment_getters[index](class_id, class_id);
            if (equipment) {
                if (count == selection - 20) {
                    break;
                }
                count++;
            }
        }
        result = 0x100000 | equipment;
        break;
    case 24:
    case 25:
    case 26:
    case 27:
        class_id = MENU_ASSETS->class_id;
        /*
         * Selections 24 to 27 address the four physical slots, including
         * zero IDs. The price argument covers one slot. For a complete set,
         * army_org_get_class_equipment_set_purchase_limit takes the minimum
         * of Goth divided by the sum of nonzero component prices and the
         * room left in each stack of 99. It assumes valid inventory rows
         * and a positive set price.
         */
        equipment = g_army_org_default_equipment_getters[selection - 24](class_id, class_id);
        D_801939DC[0] = equipment;
        D_801939DC[1] = equipment_get_price(equipment);
        /* Equipment flag 0x80 selects the third argument independently of price. */
        D_801939DC[2] = ((EquipmentRecord *)g_equipment_table)[equipment].flags & 0x80 ? 0x6D : 0x6C;
        result = 0x150042;
        break;
    case 28:
        member = (u8)((ArmyOrgSelection *)g_army_org_workspace)->member;
        if ((member >= PLAYER_CHARACTER_TABLE_COUNT) | (member == 0)) {
            primary = secondary = 1;
        } else {
            primary = g_player_character_records[member].record.primary_class_id;
            secondary = g_player_character_records[member].record.secondary_class_id;
        }
        /* This help ID uses one member's class movement type, offset by 0x6D. */
        result = (class_get_movement_type(primary, secondary) + 0x6D) | 0x150000;
        break;
    case 0:
    default:
        result = 0x30000;
        break;
    }
    return result;
}

/* === Squad and legion sort values === */
/*
 * Return a sum for squad_index and write the number of included members.
 * Modes 2 and 5 supply numerators for mean level and alignment. Modes 3
 * and 4 supply total attack and defense preview scores with no division.
 */
static s32 func_000c5c30(u8 squad_index, u8 mode, u8 *member_count)
{
    s32 total = 0;
    s32 slot;
    ArmyOrgSquad *squad;

    *member_count = 0;
    squad = &ARMY_ORG_WORKSPACE->squads[squad_index];
    for (slot = 0; slot < ARMY_ORG_SQUAD_FORMATION_SLOTS; slot++) {
        u8 member = squad->members[slot];
        u32 record_address;

        /* Empty cells never count. Soldiers count toward both combat totals only. */
        if ((member >= PLAYER_CHARACTER_TABLE_COUNT && ((mode == 2) | (mode == 5))) ||
            member == ARMY_ORG_EMPTY_SLOT) {
            continue;
        }
        record_address = (u32)g_player_character_records + member * sizeof(CharacterRecord56);
        switch (mode) {
        case 2:
            total += ((CharacterRecord56 *)record_address)->record.level;
            break;
        case 3:
            /*
             * Grid cells 0 to 2 use row 2, 3 to 5 row 1 and 6 to 8 row 0.
             * The helper multiplies power by attack count, adding one attack
             * for a different member under a living, nonpetrified leader
             * whose secondary class is 0x21.
             */
            total += army_org_calc_member_row_attack_total(squad, member, 2 - slot / 3);
            break;
        case 4:
            /*
             * Physical defense uses vitality and strength, magic defense uses
             * mentality and intelligence. Both include preview stat bonuses.
             * Both also scale by (R + 50) / 75, where R is the secondary
             * class physical resistance plus the preview resistance bonus.
             * The resistance sum calls its getter even on zero equipment IDs.
             */
            total += army_org_calc_preview_physical_defense(0, member);
            total += army_org_calc_preview_magic_defense(0, member);
            break;
        case 5:
            total += ((CharacterRecord56 *)record_address)->record.alignment;
            break;
        }
        (*member_count)++;
    }
    return total;
}

/*
 * Sum key values and member counts over all linked squads in legion.
 * Dividing once afterwards gives each included character equal weight.
 */
static inline s32 legion_total(u8 legion, s32 key, u8 *member_count)
{
    s32 slot, total = 0;
    s32 count = 0;
    u8 members;

    for (slot = 0; slot < ARMY_ORG_LEGION_SQUAD_SLOTS; slot++) {
        u8 squad = ARMY_ORG_WORKSPACE->legions[legion].squads[slot];
        if (squad != ARMY_ORG_EMPTY_SLOT) {
            total += func_000c5c30(squad, key, &members);
            count += members;
        }
    }
    *member_count = count;
    return total;
}

#define SORT_ORDER D_80193A51[MENU_ASSETS->sort_index]
#define CHARACTER(id) g_player_character_records[id].record
#define SQUAD(id) ARMY_ORG_WORKSPACE->squads[id]
#define LEGION(id) ARMY_ORG_WORKSPACE->legions[id]

/* === Roster order === */
/*
 * Reorder character IDs for mode 0, squad IDs for 1 and legion IDs for 2.
 * Use the first differing key in the selected MenuList. Compare later
 * minus earlier, negating for a reversed key. A negative result swaps
 * the entries. Exchanges can span other rows with equal keys.
 */
void army_org_sort_roster_orders(u8 mode)
{
    s32 comparison = 0;
    s32 last;
    s32 left;
    s32 right;
    s32 first, second, key_index;
    s32 order;
    u8 reverse, count;
    s32 right_value, left_value;
    /* Keep character order entry zero fixed. Both group lists start at zero. */
    s32 initial_index = !mode;

    switch (mode) {
    case 0:
        last = ARMY_ORG_WORKSPACE->member_count - 1;
        break;
    case 1:
        last = ARMY_ORG_WORKSPACE->squad_count - 1;
        break;
    case 2:
    default:
        last = ARMY_ORG_WORKSPACE->legion_count - 1;
        break;
    }

    for (first = initial_index; first < last; first++) {
        s32 selected;
        switch (mode) {
        case 0:
            selected = g_character_roster_order[first];
            break;
        case 1:
            selected = g_army_squad_order[first];
            break;
        case 2:
        default:
            selected = g_army_legion_order[first];
            break;
        }
        left = selected;
        second = first;
        while (++second <= last) {
            {
                s32 selected;

                switch (mode) {
                case 0:
                    selected = g_character_roster_order[second];
                    break;
                case 1:
                    selected = g_army_squad_order[second];
                    break;
                case 2:
                default:
                    selected = g_army_legion_order[second];
                    break;
                }
                right = selected;
            }
            /* Restart at the first preference for each pair. last is inclusive. */
            key_index = 0;
            do {
                order = SORT_ORDER.values[key_index];
                reverse = SORT_ORDER.flags[key_index];
                left_value = 0;
                right_value = 0;
                switch ((u8)order) {
                /* Key 0 reads field_34 for characters and the displayed number for groups. */
                case 0:
                    switch (mode) {
                    case 0:
                        comparison = g_player_character_records[right].field_34 - g_player_character_records[left].field_34;
                        break;
                    case 1:
                        comparison = SQUAD(right).number - SQUAD(left).number;
                        break;
                    case 2:
                    default:
                        comparison = LEGION(right).number - LEGION(left).number;
                        break;
                    }
                    break;
                /*
                 * Key 1 uses class movement for characters and cached bytes
                 * for groups. For squad priority see army_resolve_squad_movement_type.
                 * It returns the first of seven priority entries present among
                 * five inputs, including zero padding. The fallback is 7.
                 */
                case 1:
                    switch (mode) {
                    case 0: {
                        u8 right_type = class_get_movement_type(CHARACTER(right).primary_class_id,
                                                               CHARACTER(right).secondary_class_id);
                        u8 left_type = class_get_movement_type(CHARACTER(left).primary_class_id,
                                                               CHARACTER(left).secondary_class_id);
                        comparison = (u8)right_type - (u8)left_type;
                        break;
                    }
                    case 1:
                        comparison = SQUAD(right).field_1D - SQUAD(left).field_1D;
                        break;
                    case 2:
                    default:
                        comparison = LEGION(right).field_0A - LEGION(left).field_0A;
                        break;
                    }
                    break;
                /*
                 * Keys 2 and 5 divide by the character count, which must be
                 * nonzero for each group. Mode 0 leaves both values at zero.
                 */
                case 2:
                case 5:
                    switch (mode) {
                    case 1:
                        {
                            s32 right_sum = func_000c5c30(right, order, &count);
                            right_value = right_sum / count;
                        }
                        {
                            s32 left_sum = func_000c5c30(left, order, &count);
                            left_value = left_sum / count;
                        }
                        break;
                    case 2:
                        right_value = legion_total(right, order, &count);
                        right_value /= count;
                        left_value = legion_total((u8)left, order, &count);
                        left_value /= count;
                        break;
                    }
                    comparison = right_value - left_value;
                    break;
                /* Keys 3 and 4 compare totals across the formation, including soldiers. */
                case 3:
                case 4:
                    switch (mode) {
                    case 1:
                        right_value = func_000c5c30(right, order, &count);
                        left_value = func_000c5c30(left, order, &count);
                        break;
                    case 2:
                        right_value = legion_total(right, order, &count);
                        left_value = legion_total((u8)left, order, &count);
                        break;
                    }
                    comparison = right_value - left_value;
                    break;
                /* Keys 6 through 9 always interpret the order entries as character IDs. */
                case 6:
                    comparison = CHARACTER(right).level - CHARACTER(left).level;
                    break;
                case 7:
                    comparison = CHARACTER(right).secondary_class_id - CHARACTER(left).secondary_class_id;
                    break;
                case 8:
                    comparison = CHARACTER(right).alignment - CHARACTER(left).alignment;
                    break;
                case 9:
                    comparison = CHARACTER(right).element - CHARACTER(left).element;
                    break;
                }
                key_index++;
            } while (!comparison && key_index <= SORT_ORDER.last);
            /* Use the direction of the key that broke the tie. */
            if (reverse) {
                comparison = -comparison;
            }
            if (comparison < 0) {
                u8 saved;
                u8 *first_slot, *second_slot;
                switch (mode) {
                case 0:
                    first_slot = first + g_character_roster_order;
                    second_slot = second + g_character_roster_order;
                    break;
                case 1:
                    first_slot = first + g_army_squad_order;
                    second_slot = second + g_army_squad_order;
                    break;
                case 2: default:
                    first_slot = first + g_army_legion_order;
                    second_slot = second + g_army_legion_order;
                    break;
                }
                saved = *first_slot;
                *first_slot = *second_slot;
                *second_slot = saved;
                /* The new first ID must face the rest of the later entries. */
                left = right;
            }
        }
    }
}

/* === Inventory order === */
/*
 * Sort the selected stock rows in place. CATEGORY is one based. Subtract
 * one to select an inventory MenuList, with indices 0 through 5 for
 * equipment and the rest for items. As in the roster sort, ties advance
 * to the next key and a reverse flag selects descending order.
 */
void army_org_sort_inventory_entries(void)
{
    s32 first, second, key, comparison, sort_key;
    s32 first_index, second_index, first_id, second_id, last;
    u8 reverse, category;

    category = (u8)(CATEGORY(g_army_org_workspace) - 1);
    last = ARMY_ORG_WORKSPACE->field_1DED - 1;

    if (category < 6) {
        for (first = 0; first < last; first++) {
            /* ROW_INDEX gives a stock index. The ID in that record selects the data table. */
            first_index = ROW_INDEX(g_army_org_workspace, first);
            first_id = g_equipment_inventory[first_index].equipment_id;
            for (second = first + 1; second <= last; second++) {
                second_index = ROW_INDEX(g_army_org_workspace, second);
                second_id = g_equipment_inventory[second_index].equipment_id;
                key = 0;
                do {
                    sort_key = D_801939E9[category].values[key];
                    reverse = D_801939E9[category].flags[key];
                    switch (sort_key) {
                    case 0:
                        comparison = g_equipment_table[second_id].category - g_equipment_table[first_id].category;
                        break;
                    case 1:
                        /*
                         * Key 1 compares signed strength bonuses only for category
                         * index 1. Other equipment uses physical resistance.
                         */
                        if (category == 1) {
                            comparison = equipment_get_strength_bonus(second_id) - equipment_get_strength_bonus(first_id);
                        } else {
                            comparison = equipment_get_physical_resistance_bonus((u16)second_id) - equipment_get_physical_resistance_bonus((u16)first_id);
                        }
                        break;
                    case 2:
                        comparison = g_equipment_table[second_id].element - g_equipment_table[first_id].element;
                        break;
                    case 3:
                        /* Sort by all copies, including equipped ones. */
                        comparison = g_equipment_inventory[second_index].total_count - g_equipment_inventory[first_index].total_count;
                        break;
                    case 4:
                        /* Key 4 uses the full table price in both inventory paths. */
                        comparison = g_equipment_table[second_id].price - g_equipment_table[first_id].price;
                        break;
                    case 5:
                    default:
                        comparison = MENU_ASSETS->sort_names->equipment[second_id].key -
                                     MENU_ASSETS->sort_names->equipment[first_id].key;
                        break;
                    }
                    key++;
                } while (!comparison && key <= D_801939E9[category].last);
                if (reverse) {
                    comparison = -comparison;
                }
                if (comparison < 0) {
                    InventoryEntry swap;
                    /*
                     * This project's bcopy takes the source first. Swap the ID
                     * and both counts together, leaving the list indices fixed.
                     */
                    bcopy(&g_equipment_inventory[first_index], &swap, sizeof(swap));
                    bcopy(&g_equipment_inventory[second_index], &g_equipment_inventory[first_index], sizeof(swap));
                    bcopy(&swap, &g_equipment_inventory[second_index], sizeof(swap));
                    first_id = second_id;
                }
            }
        }
    } else {
        for (first = 0; first < last; first++) {
            first_index = ROW_INDEX(g_army_org_workspace, first);
            first_id = g_item_inventory[first_index].field00;
            for (second = first + 1; second <= last; second++) {
                second_index = ROW_INDEX(g_army_org_workspace, second);
                second_id = g_item_inventory[second_index].field00;
                key = 0;
                do {
                    sort_key = D_801939E9[category].values[key];
                    reverse = D_801939E9[category].flags[key];
                    switch (sort_key) {
                    case 0:
                        /* Item key 0 uses the byte at +4 in ItemRecord. */
                        comparison = D_8018E6CC[second_id].field_04[0] - D_8018E6CC[first_id].field_04[0];
                        break;
                    case 1:
                    case 2:
                        /* Equipment bonus and element keys always tie for items. */
                        comparison = 0;
                        break;
                    case 3:
                        /*
                         * field03 is total stock. The sale limit is field03 minus
                         * field02 for items, or total_count minus equipped_count
                         * for equipment. See army_org_update_inventory_sale_menu.
                         */
                        comparison = g_item_inventory[second_index].field03 - g_item_inventory[first_index].field03;
                        break;
                    case 4:
                        comparison = D_8018E6CC[second_id].price - D_8018E6CC[first_id].price;
                        break;
                    case 5:
                    default:
                        /* Use the item name key from table 1 instead of equipment table 0. */
                        comparison = MENU_ASSETS->sort_names->items[second_id].key -
                                     MENU_ASSETS->sort_names->items[first_id].key;
                        break;
                    }
                    key++;
                } while (!comparison && key <= D_801939E9[category].last);
                if (reverse) {
                    comparison = -comparison;
                }
                if (comparison < 0) {
                    ScenarioInventory swap;
                    bcopy(&g_item_inventory[first_index], &swap, sizeof(swap));
                    bcopy(&g_item_inventory[second_index], &g_item_inventory[first_index], sizeof(swap));
                    bcopy(&swap, &g_item_inventory[second_index], sizeof(swap));
                    first_id = second_id;
                }
            }
        }
    }
}

/* === Class and member sprites === */
/* Replace the active class resource at 0x68 and its pixel pointer at 0x70. */
void army_org_load_class_sprite(s32 resource_index, s32 grayscale)
{
    u16 *loaded_pixels;
    u16 *pixels;
    u8 *data;
    u8 *early_data;
    u16 active_index;
    void *resource;
    u32 index;

    early_data = g_army_org_workspace;
    active_index = ((ArmyOrgSpritePreview *)early_data)->active;
    resource = ((MenuAssets *)early_data)->resources[active_index];
    if (resource != 0) {
        resource_free(resource);
        early_data = g_army_org_workspace;
        active_index = ((ArmyOrgSpritePreview *)early_data)->active;
        ((MenuAssets *)early_data)->resources[active_index] = 0;
    }

    resource = class_load_sprite(resource_index & 0xFF, D_801939D3, &loaded_pixels);
    data = g_army_org_workspace;
    active_index = ((ArmyOrgSpritePreview *)data)->active;
    ((MenuAssets *)data)->resources[active_index] = resource;
    active_index = ((ArmyOrgSpritePreview *)data)->active;
    ((MenuAssets *)data)->pixels[active_index] = loaded_pixels;

    /* A nonzero low byte applies the warm transform to all 80 entries in place. */
    if ((grayscale & 0xFF) != 0) {
        pixels = loaded_pixels;
        for (index = 0; index < 80; index++, pixels++) {
            u16 pixel = *pixels;
            u32 packed = pixel & 0xFFFF;
            f32 intensity;
            u32 first_channel;
            u32 red;
            u32 green;
            u32 blue;

            intensity = ((f32)(s32)(packed >> 11) * 0.59f)
                + ((f32)(s32)((packed >> 6) & 0x1F) * 0.3f)
                + ((f32)(s32)((packed >> 1) & 0x1F) * 0.11f)
                + 0.5f;
            if (31.0f < intensity) {
                intensity = 31.0f;
            }
            first_channel = (u32)intensity;
            red = first_channel;
            green = (u32)intensity;
            blue = (u32)(intensity * 0.8f);
            *pixels = (red << 11) | (green << 6) | (blue << 1) | (pixel & 1);
        }
    }
}

/* Prepare the next sprite table for member, routing seven secondary classes via func_000c6fe8. */
void army_org_prepare_member_sprite_preview(u16 member)
{
    u16 index = member;
    u8 variant;
    u8 primary, secondary;
    u16 weapon;
    SpriteTable *table;

    switch (g_player_character_records[index].record.secondary_class_id) {
    case 11: case 15: case 20: case 22: case 26: case 33: case 34:
        func_000c6fe8(member);
        break;
    default:
        /* Toggle the slot at 0x24EC and release any old table in that slot. */
        advance_sprite_preview();
        variant = D_801939D3;
        primary = g_player_character_records[index].record.primary_class_id;
        secondary = g_player_character_records[index].record.secondary_class_id;
        weapon = preview_weapon((u8)index);
        table = func_000708c0(primary, secondary, variant, 1, weapon, 1);
        ARMY_ORG_SPRITE_PREVIEW->tables[ARMY_ORG_SPRITE_PREVIEW->active] = table;
        break;
    }
}

/* Skip 0xFF, otherwise build a character or soldier preview and load its class sprite. */
void func_000c6fe8(u16 member)
{
    u8 primary, secondary, variant;
    s32 status, grayscale;
    s32 weapon;
    s32 count;
    s32 side;
    SpriteTable *table;
    u16 equipment;

    if (member == ARMY_ORG_EMPTY_SLOT) {
        return;
    }
    advance_sprite_preview();
    variant = D_801939D3;
    side = 1;
    if (member >= ARMY_ORG_SOLDIER_MEMBER_START) {
        READ_SOLDIER_PREVIEW(member, secondary, primary, weapon, count, status);
    } else {
        primary = g_player_character_records[member].record.primary_class_id;
        secondary = g_player_character_records[member].record.secondary_class_id;
        equipment = preview_weapon((u8)member);
        status = g_player_character_records[member].record.status_flags;
        weapon = equipment;
        count = 1;
    }
    /* The petrification bit selects both the table builder and the class tint. */
    grayscale = status & CHARACTER_STATUS_PETRIFIED;
    if (grayscale) {
        table = func_00070890(primary, secondary, variant, side, weapon, count);
        status = ARMY_ORG_SPRITE_PREVIEW->active;
        ARMY_ORG_SPRITE_PREVIEW->tables[status] = table;
    } else {
        table = func_00070864(primary, secondary, variant, side, weapon, count);
        ARMY_ORG_SPRITE_PREVIEW->tables[ARMY_ORG_SPRITE_PREVIEW->active] = table;
    }

    army_org_load_class_sprite(primary, grayscale);
}
