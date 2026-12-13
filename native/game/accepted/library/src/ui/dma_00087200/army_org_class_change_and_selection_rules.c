/*
 * Army organization class changes, equipment purchases and selection rules
 *
 * PromotionMenu overlays g_army_org_workspace. The pointer at +0x80 addresses eight
 * requirement bytes per target class. The member byte is at +0x18B, the selected class
 * halfword at +0x5E8 and the last qualification error at +0x5ED. The halfword list starts at
 * +0x1C0E with its count at +0x1BFC.
 *
 * When editing class access, check the family list, the member checks and
 * army_org_can_change_class together. A listed choice can still fail a later test. For
 * equipment edits, compare the price of a whole set with the cost of covering a particular
 * member's missing gear. These routines quote prices without debiting Goth.
 */
#include "game/army_org.h"
#include "game/army_org_formation_rows.h"
#include "game/army_org_list_checks.h"
#include "game/army_org_motion.h"
#include "game/army_org_selection_list.h"
#include "game/character_equipment.h"
#include "game/character_equipment_preview.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"
#include "game/equipment_data.h"

typedef struct {
    u8 reserved_000[0x80];
    u8 *requirements;
    u8 reserved_084[0xA4 - 0x84];
    u16 flags_A4;
    u8 reserved_0A6[0x130 - 0xA6];
    u16 flags;
    u8 reserved_132[0x18B - 0x132];
    u8 member;
    u8 reserved_18C[0x5E8 - 0x18C];
    u16 selected_class;
    u16 position;
    u8 reserved_5EC;
    u8 error;
    u8 reserved_5EE[0x1BF6 - 0x5EE];
    u16 selected_count, available_count, eligible_count;
    u16 count;
    u8 reserved_1BFE[0x1C0E - 0x1BFE];
    u16 classes[0];
} PromotionMenu;

/* Keep the class list offset last in the address calculation for KMC. */
#define PROMOTION_CLASSES_OFFSET ARMY_ORG_OFFSETOF(PromotionMenu, classes)

struct PreviewStatMultipliers {
    float values[3];
};

extern CharacterRecord56 D_80193BC0_copy[];
extern u8 D_80193BD1[][0x38];
extern const u8 D_801EF3B8[];
extern u32 g_player_goth;
extern struct {
    u8 pad[4];
    u16 state;
} *D_800C4BBC;
extern u16 g_class_change_table[];
extern u8 g_unlocked_class_flags[];
extern u8 D_801EF370[];
extern u16 D_8018C414[][16];
extern const double D_801EFBB8;
extern const double D_801EFBC0;
extern struct PreviewStatMultipliers data_000dc600[];
extern u8 D_80191010[];
extern u8 D_80190F81;
extern u8 D_80187C59[][72];

unsigned char D_8016DEC4(int, int);
s32 army_org_class_change_masks_compatible(s32 current_class, s32 new_class);
s32 event_flag_test(s16 flag);
unsigned int func_0016F9D4(int equipment_id);
int D_8016B6FC(int);
void func_00023780(void *destination, u32 bytes);
float func_00020bf0(float angle);
float sinf(float angle);
extern float __builtin_sqrtf(float value);
u8 class_get_leadership(s32, s32);
u8 class_get_equipment_slot_lock_mask(int, int);
u8 attack_resolve_effective_category(u8 *attack, s32 primary, s32 secondary,
        s32 attack_id, u8 element, u16 first, u16 second, u16 third, u16 fourth);
u16 army_org_calc_preview_dexterity_attack_power(u8 table, u8 member, u8 row);
u16 army_org_calc_preview_physical_attack_power(u8 table, u8 member, u8 row);
u16 army_org_calc_preview_magic_attack_power(u8 table, u8 member, u8 row);

int army_org_is_class_change_purchase_blocked(int equipment_id);
static s32 func_000bf88c(u8 class_id);
s32 army_org_get_class_equipment_set_price(u8 class_id);
s32 army_org_calc_class_change_equipment_cost(s32 character_index, s32 class_index);

#define CLASS_CHANGE_ERROR(menu) (((PromotionMenu *)(menu))->error)
#define RESET_CLASS_CHANGE_ERROR(menu) do { CLASS_CHANGE_ERROR(menu) = 0; } while (0)
/* Stop at the next test after a failure. A limit of 0xFF skips just its own comparison. */
#define CHECK_CLASS_STAT(number, field, compare) {                          \
    if (!(u8)valid) {                                                       \
        goto finish;                                                        \
    }                                                                       \
    limit = requirements[number];                                           \
    if (limit != 0xFF) {                                                    \
        valid = (u32)entry->record.field compare (u32)limit ? valid : 0;    \
    }                                                                       \
}
#define PROMOTION_MENU ((PromotionMenu *)g_army_org_workspace)
/* These accesses embed retail addresses. The outer selector loop relocates its table. */
#define ITEM_VALUES ((const u16 (*)[16])0x8018C414)
#define INVENTORY_RECORDS ((InventoryEntry *)0x80196B00)
#define CLASS_EQUIPMENT_SELECTORS ((EquipmentSelector *)0x801EF288)

/* === Leadership and protection === */
/*
 * Return whether the leader of squad index has leadership 2. The caller must supply a valid
 * leader cell. Availability and squad flags are separate tests.
 */
s32 army_org_squad_leader_has_legion_leadership(u8 index)
{
    ArmyOrgSquad *squad = &ARMY_ORG_WORKSPACE->squads[index];
    u8 leader = squad->members[squad->leader];
    CharacterRecord *character = &D_80193BC0_copy[leader].record;
    return D_8016DEC4(character->primary_class_id, character->secondary_class_id) == 2;
}

/* Find the first nonempty legion containing squad among its five slots, or return 0xFF. */
static inline u8 find_legion(u8 squad)
{
    int index;
    int slot;

    for (index = 0; index < ARMY_ORG_ACTIVE_LEGION_LIMIT; index++) {
        ArmyOrgLegion *legion = &army_org_get_workspace()->legions[index];
        if (legion->count != 0) {
            for (slot = 0; slot < ARMY_ORG_LEGION_SQUAD_SLOTS; slot++) {
                if (legion->squads[slot] == squad) {
                    return index;
                }
            }
        }
    }
    return ARMY_ORG_EMPTY_SLOT;
}

/*
 * Return 1 for an assigned squad below 0x80 occupying slot zero of its legion, else 0. The
 * assignment bit assumes the legion search succeeds.
 */
s32 army_org_is_legion_commander_squad(u8 squad)
{
    int result = 0;

    if (squad < 0x80 && (army_org_get_workspace()->squads[squad].flags & ARMY_ORG_FLAG_ASSIGNED)) {
        int legion = find_legion(squad);
        if (army_org_get_workspace()->legions[legion].squads[0] == squad) {
            result = 1;
        }
    }
    return result;
}

/* Return the first player squad with a leader containing character, or 0xFF on a miss. */
static inline u8 find_squad(u8 character)
{
    int index;
    int slot;

    for (index = 0; index < ARMY_ORG_PLAYER_SQUAD_LIMIT; index++) {
        ArmyOrgSquad *squad = &ARMY_ORG_WORKSPACE->squads[index];
        if (squad->leader != ARMY_ORG_EMPTY_SLOT) {
            for (slot = 0; slot < ARMY_ORG_SQUAD_FORMATION_SLOTS; slot++) {
                if (squad->members[slot] == character) {
                    return index;
                }
            }
        }
    }
    return ARMY_ORG_EMPTY_SLOT;
}

/*
 * Return 1 when the assigned character occupies the leader cell of its squad. The assignment
 * flag assumes a matching squad exists.
 */
s32 army_org_is_squad_leader(u8 character)
{
    int result = 0;

    if ((ARMY_ORG_WORKSPACE->members + character)->flags & ARMY_ORG_FLAG_ASSIGNED) {
        u8 squad_index = find_squad(character);
        ArmyOrgSquad *squad = &ARMY_ORG_WORKSPACE->squads[squad_index];
        if (squad->members[squad->leader] == character) {
            result = 1;
        }
    }
    return result;
}

/* Test player IDs 1 through 99 for primary class 0x51, 0x52, 0x53 or 0xA3. */
static inline u8 special_class(u8 member)
{
    u8 result = 0;
    if (member >= 100 || member == 0) {
        /* Reserve entries have no character class here. */
    } else {
        u8 cls = D_80193BD1[member][0];
        /*
         * Unsigned byte subtraction folds the three consecutive IDs into offsets 0 through 2.
         */
        if ((u8)(cls - 0x51) < 3) result = 1;
        else if (cls == 0xA3) result = 1;
    }
    return result;
}

/* Return the primary class protection test for member id. */
s32 army_org_is_protected_member(u8 id)
{
    return special_class(id);
}

/* Apply the protection test to the member in squad's leader cell. */
u8 army_org_squad_has_protected_leader(u8 squad)
{
    ArmyOrgWorkspace *workspace = ARMY_ORG_WORKSPACE;
    u8 id = workspace->squads[squad].members[workspace->squads[squad].leader];
    return special_class(id);
}

/* Check assignment bit 8 and commander slot zero for a squad ID below 0x80. */
static inline int is_commander_squad(u8 squad)
{
    int result = 0;
    if (squad < 0x80 && (ARMY_ORG_WORKSPACE->squads[squad].flags & 8)) {
        int legion = find_legion(squad);
        if (ARMY_ORG_WORKSPACE->legions[legion].squads[0] == squad) {
            result = 1;
        }
    }
    return result;
}

/*
 * Return 1 for a Soldier with member bit 0x20 set whose squad commands its legion. The group
 * headcount does not enter this test.
 */
s32 army_org_is_soldier_in_commander_squad(u8 character)
{
    int result = 0;
    if ((character != 0xFF) & (character >= 100)) {
        /* The shifted workspace base selects this Soldier's flags at member offset +0x1872. */
        if (((ArmyOrgWorkspace *)(g_army_org_workspace + character * sizeof(ArmyOrgMember)))->members[0].flags & 0x20) {
            if ((u8)is_commander_squad(find_squad(character))) {
                result = 1;
            }
        }
    }
    return result;
}

/* === Class change qualification === */
/*
 * Return 1 if the requested nonzero equipment ID matches any stored slot or current class
 * default on this player. Compare the low half of the ID and the low byte of the player
 * index.
 */
static s32 func_000bec90(s32 character_index_word, s32 target_equipment_word)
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
check_slot:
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
        /*
         * Check the default even when a different stored item covers it. The cost calculation
         * below only sees defaults that supply an effective ID.
         */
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
                    goto no_match;
                }
                goto check_slot;
            }
        }
    } else {
no_match:
        result_value = result & 0xFF;
    }
    return result_value;
}

/*
 * Return 1 if the low byte of member qualifies for the low byte of class_id, else 0. Read
 * error immediately after failure. List and count builders call this again and reset it on
 * each call. This test changes neither class nor inventory.
 */
s32 army_org_can_change_class(s32 member, s32 class_id)
{
    u8 new_class, mapped, current, primary, limit;
    u32 valid;
    s32 purchases, slot;
    u8 *requirements, *menu;
    CharacterRecord56 *entry;
    u32 member_index;

    valid = 1;
    member_index = (u8)member;
    menu = g_army_org_workspace;
    new_class = (u8)class_id;
    RESET_CLASS_CHANGE_ERROR(menu);
    entry = &g_player_character_records[member_index];
    current = entry->record.secondary_class_id;
    /* Each target indexes a row in the requirements loaded from resource 0x01E39C4E. */
    requirements = PROMOTION_MENU->requirements + new_class * 8;
    primary = entry->record.primary_class_id;
    mapped = D_801EF3B8[primary];
    /* Use the mapped ID only for a nonzero mapping and a matching related class. */
    if (mapped && g_class_records[primary].related_class_id == current) {
        current = mapped;
    }
    /*
     * Source masks 1 and 2 require overlap and either equal IDs or a nonzero source family.
     * Mask 8 requires both families to be 5. Other source masks fail with reason 1.
     */
    if ((u8)valid && !(u8)army_org_class_change_masks_compatible(current, new_class)) {
        CLASS_CHANGE_ERROR(g_army_org_workspace) = 1;
        valid = 0;
    }

    /*
     * Six inclusive minima use stored stats before gear. The last two bytes bound alignment
     * inclusively. A failed threshold leaves error zero. There is no level or gender
     * comparison here.
     */
    CHECK_CLASS_STAT(0, strength, >=);
    CHECK_CLASS_STAT(1, vitality, >=);
    CHECK_CLASS_STAT(2, intelligence, >=);
    CHECK_CLASS_STAT(3, mentality, >=);
    CHECK_CLASS_STAT(4, agility, >=);
    CHECK_CLASS_STAT(5, dexterity, >=);
    CHECK_CLASS_STAT(6, alignment, >=);
    CHECK_CLASS_STAT(7, alignment, <=);
    if (!(u8)valid) {
        goto finish;
    }

    purchases = 0;
    for (slot = 0; slot < 4; slot++) {
        /*
         * Keeping the effective class skips gear checks. Otherwise test each target default
         * independently, without reserving copies.
         */
        if (current != new_class) {
            u16 equipment = g_army_org_default_equipment_getters[slot](new_class, new_class);
            if (equipment && !(u8)func_000bec90((u8)member, equipment)) {
                u16 stock = inventory_find_equipment_index(equipment);
                InventoryEntry *inventory;
                /*
                 * A missing row fails immediately for this slot and skips the reason 3 write
                 * below.
                 */
                if (stock == EQUIPMENT_INVENTORY_NOT_FOUND) {
                    valid = 0;
                    continue;
                }
                inventory = &g_equipment_inventory[stock];
                /*
                 * One free copy suffices. With none free, test the purchase flag before
                 * counting a purchase.
                 */
                if (inventory->equipped_count >= inventory->total_count) {
                    if ((u8)army_org_is_class_change_purchase_blocked(equipment)) {
                        valid = 0;
                    } else {
                        purchases++;
                    }
                }
                /*
                 * A previous miss leaves valid clear, so a later stock match can set reason
                 * 3.
                 */
                if (!(u8)valid) {
                    CLASS_CHANGE_ERROR(g_army_org_workspace) = 3;
                }
            }
        }
    }

    /* Only a still valid change requiring purchases reaches the state and funds tests. */
    if (((u8)valid != 0) & ((u8)purchases != 0)) {
        u8 *state = *(u8 **)D_800C4BBC->pad;
        /*
         * Read the pointer in the first word of D_800C4BBC's record. A halfword of 3 at
         * offset +4 in the pointed record blocks the purchase with reason 5.
         */
        if (state && *(u16 *)(state + 4) == 3) {
            CLASS_CHANGE_ERROR(g_army_org_workspace) = 5;
            valid = 0;
        }
    }
    if (((u8)valid != 0) & ((u8)purchases != 0)) {
        /* Equal funds suffice. Compare Goth to the member's shortfall cost. */
        if ((u32)g_player_goth < (u32)army_org_calc_class_change_equipment_cost((u8)member, new_class)) {
            CLASS_CHANGE_ERROR(g_army_org_workspace) = 4;
            valid = 0;
        }
    }
    /*
     * Targets 0x22 and 0x23 require event flag 3 and player field_36 == 99. This byte is
     * distinct from level and experience. Failure sets reason 2.
     */
    if ((u8)valid && (u8)(new_class - 0x22) < 2) {
        u32 allowed = valid & -(event_flag_test(3) != 0);
        u32 qualifies = entry->field_36 == 99;
        valid = allowed & -qualifies;
        if (!(u8)valid) {
            CLASS_CHANGE_ERROR(g_army_org_workspace) = 2;
        }
    }
finish:
    return (u8)valid;
}

/*
 * Return the purchase restriction for the low halfword equipment ID. The equipment query
 * tests flags bit 0x80 at +0x1A.
 */
int army_org_is_class_change_purchase_blocked(int equipment_id)
{
    return func_0016F9D4(equipment_id & 0xFFFF) & 0xFF;
}

/* === Class choices and supply counts === */
/*
 * Extract the family from bits 8 through 11 of the class halfword. IDs from 0x51 yield zero.
 */
static inline u16 class_family(u8 selected)
{
    if (selected >= 0x51) return 0;
    return ((u8 *)g_class_change_table)[selected * 2] & 15;
}

/*
 * Build a zero terminated class list for the selected member. Count disabled entries too. Bit
 * 0x80 on an output ID marks a disabled choice.
 */
void army_org_build_class_change_list(void)
{
    s32 count = 0;
    s32 index = 0;
    u8 selected = ((u8 *)&PROMOTION_MENU->selected_class)[1];
    s32 selected_family = class_family(selected);
    s32 family;
    u16 *cursor;
    u16 entry;

    family = (s16)selected_family;
    /* Family zero displays only the selected class, disabled even without an unlock test. */
    if (selected_family == 0) {
        PromotionMenu *menu = PROMOTION_MENU;
        u16 disabled = menu->selected_class | 0x80;
        s32 offset = count * 2;
        *(u16 *)((u32)menu + offset + PROMOTION_CLASSES_OFFSET) = disabled;
        count++;
    } else {
        cursor = &g_class_change_table[index];
        /*
         * Scan through the table from ID zero. Family 1 also admits 0x26 and 0x2B, and family
         * 2 also admits 0x26. Each still needs its unlock bit.
         */
        while ((entry = *cursor++) != 0xFFFF) {
            if (((entry >> 8) & 15) == (u16)family ||
                /* The retail family-1 path tests class 0x2B twice. */
                ((u16)family == 1 && (((index == 0x26) | (index == 0x2B)) || index == 0x2B)) ||
                (((u16)family == 2) & (index == 0x26))) {
                if (g_unlocked_class_flags[index / 8] & D_801EF370[index % 8]) {
                    PromotionMenu *menu = PROMOTION_MENU;
                    s32 choice = (u8)index;
                    *(u16 *)((u32)menu + (u32)(count << 1) + PROMOTION_CLASSES_OFFSET) = choice;
                    /*
                     * Only families 1, 2 and 5 can enable a different class that passes
                     * qualification.
                     */
                    if (menu->selected_class == choice ||
                        (((u32)(family - 1) >= 2) & ((u16)family != 5)) ||
                        !(u8)army_org_can_change_class(PROMOTION_MENU->member, choice)) {
                        *(u16 *)((u32)g_army_org_workspace + (u32)(count << 1) + PROMOTION_CLASSES_OFFSET) |= 0x80;
                    }
                    count++;
                }
            }
            index++;
        }
    }
    {
        PromotionMenu *menu = PROMOTION_MENU;
        s32 offset = count * 2;
        menu->count = count;
        *(u16 *)((u32)menu + offset + PROMOTION_CLASSES_OFFSET) = 0;
    }
}

/*
 * Write three counts for the selected class. Count current holders, holders plus other
 * qualifiers limited by free stock, and holders plus all other qualifiers. Scan populated
 * player rows 1 through 99.
 */
void army_org_count_class_change_availability(void)
{
    s32 index;
    u32 eligible = 0;
    u32 available = 0;
    u32 selected = 0;
    u8 class_id;
    PromotionMenu *menu;

    for (index = 1; index < CHARACTER_TABLE_CAPACITY; index++) {
        CharacterRecord *character = &g_player_character_records[index].record;
        u8 primary = character->primary_class_id;
        u8 mapped = D_801EF3B8[(u8)primary];
        u8 effective = character->secondary_class_id;

        if (mapped && g_class_records[primary].related_class_id == effective) {
            effective = mapped;
        }
        if (primary) {
            u16 current = PROMOTION_MENU->selected_class;
            /* Current holders bypass qualification and enter both outer totals. */
            if (effective == current) {
                selected++;
                eligible++;
            } else if ((u8)army_org_can_change_class((u8)index, (u8)current)) {
                available++;
                eligible++;
            }
        }
    }
    /*
     * Each nonzero default limits the additional count to its free stock. If all four IDs are
     * zero, every additional qualifier remains in the count.
     */
    class_id = g_army_org_workspace[0x5E9];
    for (index = 0; index < 4; index++) {
        u16 item = g_army_org_default_equipment_getters[index](class_id, class_id);
        if (item) {
            /*
             * The lookup narrows to a byte without a miss check. Index 0x1FF becomes 255 and
             * rows above 255 wrap.
             */
            u8 inventory_index = inventory_find_equipment_index(item);
            /* The difference is stored unsigned. Equipped counts above total would wrap. */
            u32 count = g_equipment_inventory[inventory_index].total_count
                      - g_equipment_inventory[inventory_index].equipped_count;
            if (count >= available) {
                count = available;
            }
            available = count;
        }
    }
    menu = PROMOTION_MENU;
    menu->selected_count = selected;
    menu->available_count = selected + available;
    menu->eligible_count = eligible;
}

/* === Complete equipment sets === */
/*
 * Refresh availability and list unlocked classes with table bit 0x8000. Mark a set disabled
 * if its full price exceeds Goth or any required stack is already full.
 */
void army_org_build_purchasable_class_list(void)
{
    s32 index;
    u16 *cursor;
    s32 position;
    u16 entry;
    army_org_count_class_change_availability();
    index = 0;
    cursor = g_class_change_table;
    /* Entry 16 of the shared list is +0x1C0E, the first class halfword. */
    position = 0x10;
    while ((entry = *cursor++) != 0xFFFF) {
        if ((entry & 0x8000) && (g_unlocked_class_flags[index / 8] & D_801EF370[index % 8])) {
            u8 class_id = index;
            *(u16 *)&ARMY_ORG_WORKSPACE->list_entries[position] = class_id;
            /*
             * This listing checks full stacks and funds separately from class change purchase
             * restrictions.
             */
            if ((u32)g_player_goth < (u32)army_org_get_class_equipment_set_price(class_id) || (u8)func_000bf88c(class_id) != 0) {
                *(u16 *)&ARMY_ORG_WORKSPACE->list_entries[position] |= 0x80;
            }
            position++;
        }
        index++;
    }
    *(u16 *)&ARMY_ORG_WORKSPACE->list_entries[position] = 0;
    PROMOTION_MENU->count = position - 0x10;
}

/*
 * Return 1 if any of the squad's nine cells equals member. The slot argument is unused, so no
 * cell is excluded. A search for 0xFF can match a gap.
 */
u8 army_org_squad_contains_member(u8 index, u8 member, u8 slot)
{
    u8 found = 0;
    s32 position;
    ArmyOrgSquad *squad = &ARMY_ORG_WORKSPACE->squads[index];
    for (position = 0; position < 9; position++) {
        if (squad->members[position] == member) {
            found++;
            break;
        }
    }
    return found;
}

/*
 * Return the smallest of 99, the remaining room in each required stack and the number of
 * complete sets affordable with current Goth. This calculation assumes valid stock indices
 * and a nonzero set price.
 */
s32 army_org_get_class_equipment_set_purchase_limit(u8 class_id)
{
    s32 slot;
    s32 limit;
    u32 price;
    s32 affordable;
    InventoryEntry *stock;
    s32 class_word;

    slot = 0;
    limit = EQUIPMENT_INVENTORY_MAX_STACK;
    price = 0;
    class_word = class_id;
    stock = g_equipment_inventory;

    for (; slot < 4; slot++) {
        u16 equipment = g_army_org_default_equipment_getters[slot](class_word, class_word);
        if (equipment != 0) {
            s32 room;
            /*
             * Repeated defaults add their price each time. The room calculation uses the same
             * stack total each time even though the purchase adds stock once per slot.
             */
            price += g_equipment_table[equipment].price;
            /*
             * Use total stock, including equipped copies. The 0x1FF lookup miss has no guard
             * here.
             */
            room = EQUIPMENT_INVENTORY_MAX_STACK -
                stock[(u16)inventory_find_equipment_index(equipment)].total_count;
            if (room < limit) {
                limit = room;
            }
        }
    }
    /* Integer division discards the remainder before the final comparison. */
    affordable = (u32)g_player_goth / price;
    if (affordable < limit) {
        limit = affordable;
    }
    return limit;
}

/*
 * Return 1 if any nonzero default has an existing stack with at least 99 copies. Skip missing
 * rows when testing the list entry.
 */
static s32 func_000bf88c(u8 class_id)
{
    s32 index;
    s32 full;
    for (index = 0, full = 0; index < 4; index++) {
        u16 equipment = g_army_org_default_equipment_getters[index](class_id, class_id);
        if (equipment != 0) {
            u16 slot = D_8016B6FC(equipment);
            if (slot != 0x1FF && g_equipment_inventory[slot].total_count >= 99) {
                full = 1;
            }
        }
    }
    return full;
}

/*
 * Sum prices for each nonzero class default, counting repeated IDs per slot. Stock on hand
 * gives no discount on a complete set.
 */
s32 army_org_get_class_equipment_set_price(u8 class_id)
{
    s32 slot;
    s32 sum;
    for (slot = 0, sum = 0; slot < 4; slot++) {
        u16 equipment = g_army_org_default_equipment_getters[slot](class_id, class_id);
        if (equipment != 0) {
            /* The table view starts at price offset +8 and advances 16 halfwords per ID. */
            sum += D_8018C414[equipment][0];
        }
    }
    return sum;
}

/* === Equipment cost for one class change === */
/* Read stored fields 0 through 2 for slots 1 through 3. Other selectors read field 3. */
static inline u32 stored_equipment(const CharacterRecord *character, u8 slot)
{
    switch (slot) {
    case 1: return character->equipment_slot_0;
    case 2: return character->equipment_slot_1;
    case 3: return character->equipment_slot_2;
    default: return character->equipment_slot_3;
    }
}

/*
 * Read a character at base plus offset. For an empty slot from 1 through 4, return its class
 * default instead.
 */
static inline u32 equipment_with_class_default(s32 slot, u32 offset, u32 base)
{
    u32 callback_slot, primary, secondary, item;
    const CharacterRecord *character;
    u8 slot_word = slot;
    character = (const CharacterRecord *)(offset + base);
    primary = character->primary_class_id;
    secondary = character->secondary_class_id;
    item = stored_equipment(character, (u8)slot_word);
    callback_slot = (u8)slot_word;
    if ((u16)item == 0 && ((callback_slot != 0) & (callback_slot < 5))) {
        item = CLASS_EQUIPMENT_SELECTORS[callback_slot - 1](primary, secondary);
    }
    return (u16)item;
}

/* Return whether the caller supplied both a buffer and a nonzero count. */
static inline int equipment_buffer_present(const u16 *buffer, unsigned count)
{
    return buffer && count;
}

/*
 * Fill eight halfwords for this player. The first four hold stored IDs. The next four hold
 * effective IDs only where they differ from the stored value.
 */
static inline void collect_equipment(s32 character_index, u16 *equipment)
{
    int slot, index;
    int written;
    character_index = (u8)character_index;

    index = 0;
    written = 0;
    do {
        u32 actual, alternative;

        slot = index + 1;
        actual = stored_equipment(&g_player_character_records[(u8)character_index].record, slot);
        equipment[written] = actual;
        alternative = equipment_with_class_default(slot, (u8)character_index * sizeof(*g_player_character_records), (u32)g_player_character_records);
        equipment[4 + written] = alternative;
        /*
         * An override hides the corresponding default from this buffer. An empty stored slot
         * can contribute its default in the second half.
         */
        if (equipment[written] == (u16)alternative) {
            equipment[4 + written] = 0;
        }
        index++;
        written++;
    } while (index + 1 < 5);
}

/*
 * Quote the Goth needed for the target class defaults. Charge a slot only when no free copy
 * exists and the member's eight entries contain no match. Both indices use their low bytes.
 */
s32 army_org_calc_class_change_equipment_cost(s32 character_index, s32 class_index)
{
    u16 equipment[8];
    int slot, total;

    func_00023780(equipment, 4 * sizeof(*equipment));
    character_index &= 0xFF;
    if (equipment_buffer_present(equipment + 4, 4)) {
        collect_equipment(character_index, equipment);
    }

    for (slot = 0, total = 0; slot < 4; slot++) {
        u32 item = g_army_org_default_equipment_getters[slot]((u8)class_index, (u8)class_index);
        u32 item_id = item & 0xFFFF;

        if (item_id != 0) {
            int entry;
            u32 stock = (u16)inventory_find_equipment_index(item_id);
            int available = 0;

            /*
             * A stock miss supplies no free copy. A matching ID on the character can still
             * cover it.
             */
            if (stock != 0x1FF) {
                available = INVENTORY_RECORDS[stock].equipped_count < INVENTORY_RECORDS[stock].total_count;
            }
            /*
             * A successful match is reusable. Repeated target IDs never consume a free or
             * held copy in this calculation.
             */
            for (entry = 0; entry < 8; entry++) {
                if ((item & 0xFFFF) == equipment[entry]) {
                    available++;
                    break;
                }
            }
            /*
             * A default hidden by an override can pass func_000bec90 yet still cost Goth
             * here.
             */
            if ((u8)available == 0) {
                total += ITEM_VALUES[(u16)item][0];
            }
        }
    }
    return total;
}

/* === Class change motion === */
/* Set velocity from degrees and speed, zero the position and take a 0.26 velocity step. */
void army_org_init_class_change_motion(ArmyOrgMotion *motion, float degrees, float velocity)
{
    float angle = degrees * D_801EFBB8 / D_801EFBC0;
    float drag = 0.0068f;
    float gravity = 9.8f;
    float magnitude;
    float ax, ay;
    float vx;

    motion->vx = velocity * func_00020bf0(angle);
    motion->vy = velocity * sinf(angle);
    magnitude = __builtin_sqrtf(motion->vx * motion->vx + motion->vy * motion->vy);
    vx = motion->vx;
    motion->speed = magnitude;
    ax = magnitude * -drag * vx;
    ay = -gravity - magnitude * drag * motion->vy;
    motion->x = 0;
    motion->y = 0;
    motion->vx = vx + ax * 0.26f;
    motion->vy += ay * 0.26f;
}

/* The final double in the preview data scales the vertical displacement. */
static inline double vertical_motion_scale(void)
{
    return *(const double *)((const u8 *)data_000dc600 + 0x28);
}

/* Advance position and velocity by a 0.3 step and write integer offsets through x and y. */
void army_org_step_class_change_motion(ArmyOrgMotion *motion, s32 *x, s32 *y)
{
    float step;
    float speed;
    float x_step;
    float drag;
    float horizontal_drag;
    float velocity_y;
    float y_acceleration;
    float vx_squared;

    step = 0.3f;
    speed = motion->speed;
    x_step = motion->vx * step;
    drag = 0.0068f;
    horizontal_drag = speed * -drag;
    velocity_y = motion->vy;
    motion->y -= (velocity_y * step) * vertical_motion_scale();
    motion->vx = motion->vx + horizontal_drag * motion->vx * step;
    y_acceleration = -9.8f - (drag * speed) * motion->vy;
    motion->x -= x_step;
    vx_squared = motion->vx * motion->vx;
    motion->vy = motion->vy + y_acceleration * step;
    motion->speed = __builtin_sqrtf(vx_squared + motion->vy * motion->vy);
    *x = (s32)motion->x;
    *y = (s32)motion->y;
}

/* === Inventory space and squad selection === */
/*
 * Return the first row with equipment ID zero, or 0x116 if all rows have IDs. Zero total
 * stock alone does not free a row.
 */
int army_org_find_empty_equipment_inventory_slot(void)
{
    int count;
    InventoryEntry *record;

    count = 0;
    record = g_equipment_inventory;
    do {
        if (record->equipment_id == 0) {
            return (u16)count;
        }
        record++;
        count++;
    } while (count < 0x116);
    return (u16)count;
}

/* Return the workspace squad at index without checking its leader or flags. */
static inline ArmyOrgSquad *squad_row(u8 index)
{
    return &ARMY_ORG_WORKSPACE->squads[index];
}

/* Return 1 for a leader with a primary class, nonzero HP and clear petrification bit 4. */
static inline u8 leader_available(ArmyOrgSquad *row)
{
    CharacterRecord *character = &g_player_character_records[row->members[row->leader]].record;
    u8 available = 1;
    if (!character->primary_class_id || (character->status_flags & 4) || !character->hp)
        available = 0;
    return available;
}

/* Test whether the squad leader's class pair gives leadership exactly 2. */
static inline int leader_class(u8 squad)
{
    ArmyOrgSquad *selected = squad_row(squad);
    CharacterRecord *leader = &g_player_character_records[selected->members[selected->leader]].record;
    return class_get_leadership(leader->primary_class_id, leader->secondary_class_id) == 2;
}

/* Return whether the leader of this squad passes the protected class test. */
static inline int special_squad(u8 squad)
{
    ArmyOrgWorkspace *workspace = ARMY_ORG_WORKSPACE;
    u8 member = workspace->squads[squad].members[workspace->squads[squad].leader];
    if (special_class(member)) return 1;
    return 0;
}

/*
 * Return -1 on success or the first applicable rejection code. checks selects the tests. A
 * missing leader always gives 0 after the optional ID test. Bit 0x10 enables mode rules.
 */
s32 army_org_check_squad_selection(u8 squad, u16 checks, u8 mode)
{
    s32 result = -1;
    ArmyOrgSquad *row = squad_row(squad);

    /* Bit 8 rejects IDs starting at 129. This threshold differs from the commander test. */
    if (checks & 8)
        result = squad >= 129 ? 4 : -1;
    if (result >= 0) return result;
    if (row->leader == 255) result = 0;
    if (result >= 0) return result;
    /* Bits 1 and 2 reject a locked squad and a protected leader respectively. */
    if ((checks & 1) && (row->flags & 0x10)) result = 1;
    if (result >= 0) return result;
    if (checks & 2) {
        if (special_squad(squad)) result = 2;
    }
    if (result >= 0) return result;
    /* Bit 4 rejects a leadership 2 squad even if it could command a legion. */
    if (checks & 4) {
        if (leader_class(squad))
            result = 3;
    }
    if (result >= 0) return result;
    if (checks & 16) {
        switch (mode) {
        /* Mode 1 checks the pending bit before checking leader availability. */
        case 1:
            if (row->flags & 2) result = 5;
            else if (!leader_available(row)) result = 6;
            break;
        /* Mode 2 requires both a lock and an unavailable leader to produce code 5. */
        case 2:
            if ((row->flags & 16) && !leader_available(row)) result = 5;
            break;
        }
    }
    return result;
}

/* === Member selection === */
/* Return 1 for a character with a primary class and HP remaining and no petrification. */
static inline u8 available(CharacterRecord *c)
{
    u8 ok = 1;
    if (!c->primary_class_id || (c->status_flags & 4) || !c->hp) ok = 0;
    return ok;
}

/* Require a squad below 128 with assignment bit 8 and a match in legion slot zero. */
static inline u8 commander_squad(u8 squad)
{
    u8 result = 0;
    if (squad < 128 && (ARMY_ORG_WORKSPACE->squads[squad].flags & 8)) {
        u8 legion = find_legion(squad);
        if (ARMY_ORG_WORKSPACE->legions[legion].squads[0] == squad) result = 1;
    }
    return result;
}

/* Test the primary class against the 0x51 cutoff, including 0x51 itself. */
static inline int is_high_class(CharacterRecord *c)
{
    return c->primary_class_id >= 81;
}

/* Pass the class value through a byte parameter and return it unchanged. */
static inline u8 class_byte(u8 value)
{
    return value;
}

/* Use a nonzero override only if the primary row's related ID at +0x45 equals secondary. */
static inline u8 effective_secondary(u8 primary, u8 secondary)
{
    u8 override = D_801EF3B8[primary];
    if (override && D_80187C59[primary][0] == secondary) secondary = override;
    return secondary;
}

/*
 * Count nonempty defaults whose slot lock bit is clear. Each slot uses its own mask, from
 * 0x01 through 0x08. No inventory lookup is needed.
 */
static inline u8 usable_equipment(CharacterRecord *c)
{
    s32 slot;
    s32 mask = 1;
    u8 count;

    for (slot = 0, count = 0; slot < 4; slot++, mask <<= 1) {
        if ((u16)g_army_org_default_equipment_getters[slot](c->primary_class_id, c->secondary_class_id) &&
            !(class_get_equipment_slot_lock_mask(c->primary_class_id, c->secondary_class_id) & mask)) {
            count++;
        }
    }
    return count;
}

/*
 * Return -1 when all requested tests pass, otherwise the first rejection code. Bit 0x100
 * enables mode tests, including an early class check in mode 9. A missing primary class fails
 * even with no checks requested.
 */
s32 army_org_check_member_selection(u8 member, u16 checks, u8 mode)
{
    /* IDs from 100 use player row zero for class data but retain their own member flags. */
    u8 character = member < 100 ? member : 0;
    s32 result = -1;
    u8 *state = &ARMY_ORG_WORKSPACE->members[member].flags;
    CharacterRecord *c = &g_player_character_records[character].record;
    /* Test for the empty ID before the primary class test when bit 0x80 is requested. */
    if (checks & 128) {
        if (member == 255) result = 8;
    }
    if (result >= 0) return result;
    {
        u8 loaded = c->primary_class_id;
        if ((u8)loaded == 0) result = 0;
        if (result >= 0) return result;
        /*
         * Mode 9 tests the raw secondary before checking locks. Here a nonzero mapping always
         * wins over the related ID.
         */
        if ((checks & 256) && mode == 9) {
            u8 primary = loaded;
            u32 secondary = c->secondary_class_id;
            u8 mapped, override;
            override = D_801EF3B8[(u8)primary];
            mapped = primary;
            if (!override) mapped = D_80187C59[mapped][0];
            else mapped = override;
            /*
             * For primary IDs from 0x51, require a mapped or related ID from 1 through 0x29.
             */
            if (primary >= 81U && (!mapped || (mapped != 0 && mapped >= 42))) result = 9;
            /*
             * Reject secondary 0x24 through 0x26 and 0x2A through 0x30. Higher IDs also fail
             * when the mapped or related ID is zero or at least 0x2A.
             */
            else if ((unsigned)(secondary - 36) < 3 || (unsigned)(secondary - 42) < 7 ||
                    (secondary >= 42U && (!mapped || (mapped != 0 && mapped >= 42)))) result = 10;
        }
        if (result >= 0) return result;
    }
    /*
     * Bit 4 checks only primary IDs from 0x51. Code 3 means secondary is 0x24 through 0x26 or
     * the mapped or related ID falls outside 1 through 0x29.
     */
    if (checks & 4) {
        u8 primary = c->primary_class_id;
        u32 secondary = c->secondary_class_id;
        u8 mapped, override;
        override = D_801EF3B8[(u8)primary];
        mapped = primary;
        if (!override) mapped = D_80187C59[mapped][0];
        else mapped = override;
        if (primary >= 81U && ((u32)(secondary - 36) < 3 || !mapped || (mapped != 0 && mapped >= 42)))
            result = 3;
    }
    if (result >= 0) return result;
    /* A requested workspace lock check takes priority over availability. */
    if ((checks & 1) && (*state & 16)) result = 1;
    if (result >= 0) return result;
    if (checks & 2) {
        /*
         * For Soldier IDs this test reads status bit 4 directly, without a separate HP test.
         */
        if (member >= 100) {
            if (D_80191010[member] & 4) result = 2;
        } else if (!available(c)) result = 2;
    }
    if (result >= 0) return result;
    /*
     * These bits reject protected members, leaders, member zero and Soldier IDs in that
     * order.
     */
    if ((checks & 8) && special_class(member)) result = 4;
    if (result >= 0) return result;
    if ((checks & 16) && (u8)army_org_is_squad_leader(member)) result = 5;
    if (result >= 0) return result;
    if (checks & 32) {
        if (!member) result = 6;
    }
    if (result >= 0) return result;
    if (checks & 64) {
        if (member != 255 && member >= 100) result = 7;
    }
    if (result >= 0) return result;
    if (checks & 256) {
        u32 secondary = c->secondary_class_id;
        u8 primary = c->primary_class_id;
        switch (mode) {
        case 1:
            if (!usable_equipment(c)) result = 9;
            break;
        case 2:
            if (is_high_class(c)) result = 9;
            break;
        /*
         * Mode 3 requires leadership. Both modes 3 and 4 exclude pending or assigned members
         * via mask 0x0A.
         */
        case 3:
            if (!class_get_leadership(primary, secondary) || (*state & 10)) result = 9;
            else if (member < 100 && !available(c)) result = 10;
            break;
        case 4:
            if (*state & 10) result = 9;
            break;
        /*
         * Mode 5 requires leadership 2 in a commander squad only when both member bits 0x10
         * and 0x20 are set. Otherwise any nonzero leadership clears the leadership test.
         */
        case 5: {
            u8 leadership = class_get_leadership(primary, secondary);
            if (!leadership) result = 9;
            else if ((*state & 48) == 48 && commander_squad(find_squad(member)) && leadership != 2)
                result = 10;
            else if (member < 100 && !available(c)) result = 11;
            break;
        }
        /* Mode 6 applies the secondary class exclusions from mode 9, returning code 9. */
        case 6: {
            u8 mapped = D_801EF3B8[(u8)primary];
            if (!mapped) mapped = D_80187C59[(u8)primary][0];
            if ((unsigned)(secondary - 36) < 3 || (unsigned)(secondary - 42) < 7 ||
                (secondary >= 42U && (!mapped || (mapped != 0 && mapped >= 42)))) result = 9;
            break;
        }
        case 7:
            /*
             * Mode 7 looks for a stored override. Defaults alone leave all four fields zero.
             */
            if (!(c->equipment_slot_0 | c->equipment_slot_1 | c->equipment_slot_2 | c->equipment_slot_3))
                result = 9;
            break;
        case 8:
            /* For member zero, an empty Soldier reserve takes priority over mask 0x0A. */
            if (!member && !D_80190F81) result = 9;
            else if (*state & 10) result = 10;
            break;
        case 9: {
            u16 choice;
            /* KMC barrier: preserves register allocation and zero-extension elision for secondary. */
            do { secondary = effective_secondary(primary, secondary); } while (0);

            /*
             * Mode 9 rejects the same effective class with code 12 before testing
             * qualification.
             */
            choice = PROMOTION_MENU->selected_class;
            if (class_byte(secondary) == choice) result = 12;
            else if (!(u8)army_org_can_change_class(character, (u8)choice)) result = 11;
            break;
        }
        case 10: {
            u8 effective;
            u16 choice;
            /*
             * Mode 10 accepts a matching raw secondary here. Only a different ID needs
             * qualification.
             */
            choice = PROMOTION_MENU->selected_class;
            /* Both paths retain the same class byte across the menu selection comparison. */
            if (secondary != choice) effective = class_byte(secondary);
            else effective = class_byte(secondary);
            if (effective != choice && !(u8)army_org_can_change_class(character, (u8)choice)) result = 9;
            break;
        }
        }
    }
    return result;
}

/* === Applying selection results === */
/*
 * Apply checks and mode to all initialized members (0), player squads (1) or occupied cells
 * of the selected squad (3). Count successes and clear their bit 0x80. Other list values
 * return zero without writing flags.
 */
u16 army_org_update_selection_list_flags(u8 list, u16 checks, u8 mode)
{
    s32 index;
    s32 available = 0;
    s32 squad_offset;
    ArmyOrgSquad *squad;
    s32 result;
    u8 *flags;

    switch (list) {
    case 0:
        for (index = 0; index < ARMY_ORG_MEMBER_INIT_COUNT; index++) {
            u8 *member_flags = &ARMY_ORG_WORKSPACE->members[index].flags;
            s32 check_result = army_org_check_member_selection(index, checks, mode);
            /* Member failures 0 and 8 preserve the old mark. Other failures set it. */
            if (check_result < 0) {
                *member_flags &= 0x7F;
                available++;
            } else if ((check_result != 0) & (check_result != 8)) {
                *member_flags |= 0x80;
            }
        }
        break;
    case 1:
        for (index = 0, squad_offset = ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, squads);
             index < ARMY_ORG_PLAYER_SQUAD_LIMIT; index++, squad_offset += sizeof(ArmyOrgSquad)) {
            squad = (ArmyOrgSquad *)(g_army_org_workspace + squad_offset);
            flags = &squad->flags;
            result = army_org_check_squad_selection(index, checks, mode);
            /* For squads, codes 0 and 4 preserve the old mark. */
            if (result < 0) {
                *flags &= 0x7F;
                available++;
            } else if ((result != 0) & (result != 4)) {
                *flags |= 0x80;
            }
        }
        break;
    case 3: {
        s32 selected_squad = ((ArmyOrgSelection *)g_army_org_workspace)->squad;
        squad = &ARMY_ORG_WORKSPACE->squads[selected_squad];
        for (index = 0; index < ARMY_ORG_SQUAD_FORMATION_SLOTS; index++) {
            u8 member = squad->members[index];
            if (member != ARMY_ORG_EMPTY_SLOT) {
                u8 *member_flags;
                s32 check_result;
                /*
                 * Test the actual Soldier ID below, but write every Soldier result to member
                 * zero.
                 */
                if (member >= ARMY_ORG_SOLDIER_MEMBER_START) {
                    member_flags = &ARMY_ORG_WORKSPACE->members[0].flags;
                } else {
                    member_flags = &ARMY_ORG_WORKSPACE->members[member].flags;
                }
                check_result = army_org_check_member_selection(member, checks, mode);
                if (check_result < 0) {
                    *member_flags &= 0x7F;
                    available++;
                } else if ((check_result != 0) & (check_result != 8)) {
                    *member_flags |= 0x80;
                }
            }
        }
        break;
    }
    }
    return available;
}

/* === Attack total for one formation row === */
/*
 * Return preview power per hit times the attack count for member in row 0, 1 or 2. The squad
 * supplies the reference leader unless the menu previews a replacement.
 */
s32 army_org_calc_member_row_attack_total(ArmyOrgSquad *squad, u8 member, u8 row)
{
    CharacterRecord *character;
    u8 primary, secondary, attack, category;
    s32 power;
    u8 selected_member = member;
    s32 count;

    /*
     * Soldier IDs use record zero for element and equipment, but class pair (1, 1) for attack
     * selection, category resolution and count.
     */
    if (selected_member >= PLAYER_CHARACTER_TABLE_COUNT) {
        character = &g_player_character_records[0].record;
        primary = secondary = 1;
    } else {
        character = &g_player_character_records[(u8)selected_member].record;
        primary = character->primary_class_id;
        secondary = character->secondary_class_id;
    }
    attack = data_000dbdd8.attack_for_row[row](primary, secondary);
    /* The resolver can replace attack through its pointer. Test the resulting record below. */
    category = attack_resolve_effective_category(&attack, primary, secondary, attack,
                character->element, character->equipment_slot_0, character->equipment_slot_1,
                character->equipment_slot_2, character->equipment_slot_3);
    /* Only values 1 and 2 at attack +0x07 allow power. Dispatch by resolved category. */
    if ((u32)(g_attack_table[attack].field_06[1] - 1) < 2) {
        switch (category) {
        case 3:
            power = army_org_calc_preview_magic_attack_power(0, member, row);
            break;
        case 4:
        case 5:
            power = army_org_calc_preview_dexterity_attack_power(0, member, row);
            break;
        default:
            power = army_org_calc_preview_physical_attack_power(0, member, row);
            break;
        }
    } else {
        power = 0;
    }

    /*
     * Get the row count independently of attack replacement. A class count of 0xFF retries
     * the secondary row. Zero remains a valid count.
     */
    count = (u8)class_get_row_attack_count(primary, secondary, row);
    {
        u8 *menu = g_army_org_workspace;
        u16 leader;
        u8 slot;
        u16 flags = ((PromotionMenu *)menu)->flags_A4;
        CharacterRecord *leader_record;

        /* Bit 0x100 takes precedence and uses the occupant of the selected formation cell. */
        if (flags & 0x100) {
            slot = ((ArmyOrgSelection *)menu)->formation_slot;
            if (squad->members[slot] == ARMY_ORG_EMPTY_SLOT) {
                slot = squad->leader;
            }
            leader = squad->members[(u8)slot];
        } else if (flags & 0x400) {
            /*
             * Bit 0x400 uses the selected member byte. Both previews fall back to the actual
             * leader for an empty selected cell.
             */
            slot = menu[0x19B];
            leader = ((PromotionMenu *)menu)->member;
            if (squad->members[slot] == ARMY_ORG_EMPTY_SLOT) {
                leader = squad->members[squad->leader];
            }
        } else {
            leader = squad->members[squad->leader];
        }
        leader_record = &g_player_character_records[(u8)leader].record;
        /*
         * Add one attack for a different reference member with secondary class 0x21, nonzero
         * HP and clear petrification. The increment occurs after widening the byte count.
         */
        if (selected_member != (u8)leader && leader_record->secondary_class_id == 0x21 &&
                leader_record->hp) {
            if (!(leader_record->status_flags & CHARACTER_STATUS_PETRIFIED)) {
                count++;
            }
        }
    }
    return power * count;
}
