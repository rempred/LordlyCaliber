/*
 * Army organization roster limits, equipment and Soldier groups
 *
 * ArmyOrgWorkspace holds legions at +0x10D4, squads at +0x117C and member flags at +0x1872. A
 * squad uses nine formation cells for member IDs and ten halfwords for items. The empty
 * values differ, 0xFF for a member and zero for an item.
 *
 * CharacterRecord stores four equipment IDs at +0x2A through +0x30. Menu slots 1 through 4
 * map to fields 0 through 3. The low byte of table_mode selects player rows for zero and
 * scenario rows otherwise. When editing defaults, check the override removal and slot lock
 * tests together. Releasing a copy changes assigned stock only.
 */
#include "game/army_org.h"
#include "game/army_org_inventory_menu.h"
#include "game/army_records.h"
#include "game/character_equipment.h"
#include "game/character_equipment_preview.h"
#include "game/character_record.h"
#include "game/member_sprite_count.h"

extern u8 D_80191010[];
extern u8 D_80196AE9;
extern u16 g_player_soldier_hp_table[];

void bzero(void *memory, s32 bytes);
int inventory_find_item_index(int);
u8 class_get_unit_size(int primary, int secondary);
unsigned char class_get_equipment_slot_lock_mask(int, int);

/* The reserve count precedes the three-Soldier value by one byte. */
#define RESERVE_COUNT (((u8 *)g_player_soldier_hp_table)[0xC5])
#define FULL_VALUE (g_player_soldier_hp_table[0x63])

/* === Squad and legion order === */
/*
 * Keep the first occurrence of each squad with a leader, then append missing squads by ID.
 * The order is rewritten in place without clearing the entire unused tail.
 */
void army_org_compact_squad_order(void) {
    u8 seen[30];
    s32 i;
    s32 n;
    bzero(seen, 30);
    n = 0;
    for (i = 0; i < 30; i++) {
        s32 g = g_army_squad_order[i];
        if (g != 0xFF && ARMY_ORG_WORKSPACE->squads[g].leader != 0xFF) {
            if (++seen[g] == 1) {
                g_army_squad_order[n] = g;
                n++;
            }
        } else {
            /* An invalid row leaves a marker where the next accepted ID will go. */
            g_army_squad_order[n] = 0xFF;
        }
    }
    for (i = 0; i < 30; i++) {
        if (ARMY_ORG_WORKSPACE->squads[i].leader != 0xFF && seen[i] == 0) {
            g_army_squad_order[n] = i;
            n++;
            seen[i]++;
        }
    }
    if (n < 30) {
        g_army_squad_order[n] = 0xFF;
    }
}

/*
 * Compact nonempty legions in their existing order and append unseen ones by ID. Both passes
 * examine ten entries.
 */
void army_org_compact_legion_order(void) {
    u8 seen[10];
    s32 i;
    s32 n;
    bzero(seen, 10);
    n = 0;
    for (i = 0; i < 10; i++) {
        s32 g = g_army_legion_order[i];
        if (g != 0xFF) {
            ArmyOrgLegion *gr = ARMY_ORG_WORKSPACE->legions;
            if (gr[g].count != 0) {
                if (++seen[g] == 1) {
                    g_army_legion_order[n] = g;
                    n++;
                }
                continue;
            }
        }
        g_army_legion_order[n] = 0xFF;
    }
    for (i = 0; i < 10; i++) {
        ArmyOrgLegion *gr = ARMY_ORG_WORKSPACE->legions;
        if (gr[i].count != 0 && seen[i] == 0) {
            g_army_legion_order[n] = i;
            n++;
            seen[i]++;
        }
    }
    /*
     * Write one final marker only if fewer than six legions remain. The creation menu also
     * checks for six before looking for a commander.
     */
    if (n < 6) {
        g_army_legion_order[n] = 0xFF;
    }
}

/* === Stored equipment and class defaults === */
/*
 * Clear all four stored IDs for player k. Release one equipped copy per nonzero slot even if
 * the same ID occurs more than once.
 */
void army_org_clear_stored_equipment(u8 k) {
    CharacterRecord *c = &g_player_character_records[k].record;
    s32 i;
    u16 id;
    for (i = 0; i < 4; i++) {
        switch (i) {
            case 0:
                id = c->equipment_slot_0;
                c->equipment_slot_0 = 0;
                break;
            case 1:
                id = c->equipment_slot_1;
                c->equipment_slot_1 = 0;
                break;
            case 2:
                id = c->equipment_slot_2;
                c->equipment_slot_2 = 0;
                break;
            default:
                id = c->equipment_slot_3;
                c->equipment_slot_3 = 0;
                break;
        }
        /* No class lookup here. A zero field never releases the default it represents. */
        if (id != 0) {
            g_equipment_inventory[(u16)inventory_find_equipment_index(id)].equipped_count--;
        }
    }
}

/*
 * Store the low halfword of value in menu slot 1 to 4 of record. Other slots do nothing. The
 * caller handles inventory counts.
 */
void army_org_set_stored_equipment_slot(u8 *record, u16 slot, s32 value)
{
    CharacterRecord *character = (CharacterRecord *)record;

    switch (slot) {
    case 1:
        character->equipment_slot_0 = value;
        break;
    case 2:
        character->equipment_slot_1 = value;
        break;
    case 3:
        character->equipment_slot_2 = value;
        break;
    case 4:
        character->equipment_slot_3 = value;
        break;
    }
}

/*
 * Return the class default for character_index, ignoring overrides. Slot zero returns zero.
 * Other slots must be in the range 1 through 4.
 */
u16 army_org_get_default_equipment_slot(s32 table_mode, u8 character_index, u8 slot)
{
    const CharacterRecord *character;
    u32 equipment_id;

    if ((table_mode & 0xFF) == 0) {
        character = &g_player_character_records[character_index].record;
    } else {
        character = &g_scenario_character_records[character_index];
    }

    if (slot == 0) {
        equipment_id = 0;
    } else {
        /* Select a getter by slot, then pass both class IDs to it. */
        equipment_id = g_army_org_default_equipment_getters[slot - 1](
            character->primary_class_id, character->secondary_class_id);
    }
    return (u16)equipment_id;
}

/* Return the stored ID, including zero. Slots outside 1 through 3 read the fourth field. */
u16 army_org_get_stored_equipment_slot(s32 table_mode, u8 character_index, u8 slot)
{
    const CharacterRecord *character;

    if ((table_mode & 0xFF) == 0) {
        character = &g_player_character_records[character_index].record;
    } else {
        character = &g_scenario_character_records[character_index];
    }

    switch (slot) {
    case 1:
        return character->equipment_slot_0;
    case 2:
        return character->equipment_slot_1;
    case 3:
        return character->equipment_slot_2;
    default:
        return character->equipment_slot_3;
    }
}

/*
 * Return the effective ID for the low bytes of character_index and slot. Use a stored ID when
 * present and consult the class pair only for empty slots 1 through 4.
 */
u16 army_org_get_character_equipment(s32 table_mode, s32 character_index, s32 slot)
{
    const CharacterRecord *character;
    u8 primary_class_id;
    u8 secondary_class_id;
    u32 equipment_id;
    u32 callback_slot;

    if ((table_mode & 0xFF) == 0) {
        character = &g_player_character_records[(u8)character_index].record;
    } else {
        character = &g_scenario_character_records[(u8)character_index];
    }

    primary_class_id = character->primary_class_id;
    secondary_class_id = character->secondary_class_id;

    switch ((u8)slot) {
    case 1:
        equipment_id = character->equipment_slot_0;
        break;
    case 2:
        equipment_id = character->equipment_slot_1;
        break;
    case 3:
        equipment_id = character->equipment_slot_2;
        break;
    default:
        equipment_id = character->equipment_slot_3;
        break;
    }

    /* An invalid selector can read field 3 above but cannot request a class default. */
    callback_slot = (u8)slot;
    if ((u16)equipment_id == 0 && ((callback_slot != 0) & (callback_slot < 5))) {
        equipment_id = g_army_org_default_equipment_getters[callback_slot - 1](
            primary_class_id, secondary_class_id);
    }
    return (u16)equipment_id;
}

/* === Counting and releasing assignments === */
/*
 * Count matching item cells in unlocked player squads with leaders. A nonzero remove clears
 * each match and releases its assignment. Supply an item ID since zero also matches empty
 * cells.
 */
u16 army_org_count_or_remove_squad_items(u8 remove, u16 id) {
    s32 i;
    s32 j;
    s32 count;
    for (i = 0, count = 0; i < ARMY_ORG_PLAYER_SQUAD_LIMIT; i++) {
        ArmyOrgWorkspace *workspace = ARMY_ORG_WORKSPACE;
        ArmyOrgSquad *squad = &workspace->squads[i];
        if (squad->leader == ARMY_ORG_EMPTY_SLOT || (squad->flags & ARMY_ORG_FLAG_LOCKED)) {
            continue;
        }
        /* Inspect all ten physical cells regardless of the current carrying capacity. */
        for (j = 0; j < 10; j++) {
            u16 *item = (u16 *)((u8 *)squad + j * sizeof(u16) + ARMY_ORG_OFFSETOF(ArmyOrgSquad, items));
            if (*item == id) {
                count++;
                if (remove) {
                    /*
                     * field02 counts assigned copies. field03, the total stock, stays
                     * unchanged.
                     */
                    g_item_inventory[(u16)inventory_find_item_index(*item)].field02--;
                    *item = 0;
                }
            }
        }
    }
    return count;
}

/* Read a raw slot by its low byte using the fourth field as the fallback. */
static inline u32 stored_slot_equipment(const CharacterRecord *character, u16 slot)
{
    switch ((u8)slot) {
    case 1: return character->equipment_slot_0;
    case 2: return character->equipment_slot_1;
    case 3: return character->equipment_slot_2;
    default: return character->equipment_slot_3;
    }
}

/*
 * Resolve a stored ID or class default from a byte offset into the player table.
 * selector_base points one entry before the first getter.
 */
static inline u32 slot_equipment_or_default(u32 slot, u32 character_offset, u32 base, u32 selector_base)
{
    u32 callback_slot, primary, secondary, item;
    const CharacterRecord *character;
    u16 slot_word = slot;
    character = (const CharacterRecord *)(character_offset + base);
    primary = character->primary_class_id;
    secondary = character->secondary_class_id;
    item = stored_slot_equipment(character, (u8)slot_word);
    callback_slot = (u8)slot_word;
    if ((u16)item == 0 && ((callback_slot != 0) & (callback_slot < 5))) {
        item = (*(EquipmentSelector *)(selector_base + callback_slot * sizeof(EquipmentSelector)))(primary, secondary);
    }
    return (u16)item;
}

/*
 * Count slots matching equipment on unlocked players 1 through 99 with a secondary class. A
 * nonzero remove releases each matching override and restores the default by storing zero.
 */
u16 army_org_count_or_remove_equipment_overrides(u8 remove, u16 equipment)
{
    s32 member;
    s32 slot;
    s32 count;
    CharacterRecord56 *players = g_player_character_records;
    /* Bias the table so the loop can use one based slot numbers directly. */
    u32 selector_base = (u32)g_army_org_default_equipment_getters - sizeof(EquipmentSelector);

    count = 0;
    for (member = 1; member < PLAYER_CHARACTER_TABLE_COUNT; member++) {
        CharacterRecord *record = &players[member].record;
        u8 primary = record->primary_class_id;
        u8 secondary = record->secondary_class_id;

        if (secondary && !(ARMY_ORG_WORKSPACE->members[member].flags & ARMY_ORG_FLAG_LOCKED)) {
            for (slot = 1; slot < 5; slot++) {
                u16 selected = slot_equipment_or_default(slot, (u8)member * sizeof(CharacterRecord56),
                        (u32)players, selector_base);

                /* Even a stored ID is excluded if it equals this slot's class default. */
                if (selected == equipment &&
                        (u16)(*(EquipmentSelector *)(selector_base + slot * sizeof(EquipmentSelector)))(primary, secondary) != selected) {
                    count++;
                    if (remove) {
                        /*
                         * The inventory lookup must succeed. This path indexes the result
                         * directly.
                         */
                        g_equipment_inventory[(u16)inventory_find_equipment_index(selected)].equipped_count--;
                        switch ((u16)slot) {
                        case 1: record->equipment_slot_0 = 0; break;
                        case 2: record->equipment_slot_1 = 0; break;
                        case 3: record->equipment_slot_2 = 0; break;
                        case 4: record->equipment_slot_3 = 0; break;
                        }
                    }
                }
            }
        }
    }
    return count;
}

/* === Formation cost and roster eligibility === */
/*
 * Return the slot cost of squad. A size 2 member costs two slots in one cell. Every other
 * occupied cell costs one. army_org_validate_member_move checks neighbors separately and
 * rejects a projected cost of six or more. The saved SquadRecord has room for five member and
 * position pairs.
 */
u8 army_org_get_squad_slot_cost(u16 squad)
{
    int slot = 0;
    u8 count = 0;
    ArmyOrgSquad *entry = &ARMY_ORG_WORKSPACE->squads[squad];

    for (; slot < ARMY_ORG_SQUAD_FORMATION_SLOTS; slot++) {
        u8 member = entry->members[slot];
        /* Soldier groups use player row zero for size. Preserve the 0xFF empty marker. */
        if ((member >= ARMY_ORG_SOLDIER_MEMBER_START) & (member != ARMY_ORG_EMPTY_SLOT)) {
            member = 0;
        }
        if (member != ARMY_ORG_EMPTY_SLOT) {
            CharacterRecord *record = &g_player_character_records[member].record;
            /* Only a class size of exactly 2 carries the extra charge. */
            if (class_get_unit_size(record->primary_class_id, record->secondary_class_id) == 2) {
                count += 2;
            } else {
                count++;
            }
        }
    }
    return count;
}

/* Return whether the CharacterRecord at state has primary class ID 0x51 or higher. */
int func_000bb9e4(void *state)
{
    const CharacterRecord *character = state;

    return character->primary_class_id >= 0x51;
}

/*
 * Count nonzero class defaults whose corresponding lock bit is clear. Stored overrides and
 * available stock do not enter this test.
 */
u8 army_org_count_changeable_equipment_slots(CharacterRecord *c) {
    s32 i;
    s32 bit = 1;
    u8 n;
    /* Bits 1, 2, 4 and 8 correspond to menu slots 1 through 4 in order. */
    for (i = 0, n = 0; i < 4; i++, bit <<= 1) {
        if ((u16)g_army_org_default_equipment_getters[i](c->primary_class_id, c->secondary_class_id) != 0) {
            if (!(class_get_equipment_slot_lock_mask(c->primary_class_id, c->secondary_class_id) & bit)) {
                n++;
            }
        }
    }
    return n;
}

/*
 * Return 1 for a character with a primary class, nonzero HP and no petrification, else 0.
 * Workspace locks are checked separately.
 */
int army_org_is_character_available(void *entry) {
    const CharacterRecord *character = entry;
    int result = 1;

    if (character->primary_class_id == 0 ||
        (character->status_flags & CHARACTER_STATUS_PETRIFIED) ||
        character->hp == 0) {
        result = 0;
    }
    return result;
}

/* Return the raw menu flag used to select the menu variant and show legion totals. */
unsigned char army_org_get_legion_menu_flag(void)
{
    return D_80196AE9;
}

/*
 * Write the squad excess above 29 to a and the member excess above 95 to b, using zero for
 * each count within its limit. Return 1 if either count exceeds its limit, else 0.
 */
s32 army_org_get_roster_excess_counts(u8 *a, u8 *b) {
    s32 r;
    *a = 0;
    *b = 0;
    r = 0;
    /* The first excess occurs at 30 squads even though the order has 30 entries. */
    if (ARMY_ORG_WORKSPACE->squad_count >= 0x1E) {
        *a = ARMY_ORG_WORKSPACE->squad_count - 0x1D;
        r = 1;
    }
    /* Use member_count directly, including row zero when counted during unpacking. */
    if (ARMY_ORG_WORKSPACE->member_count >= 0x60) {
        *b = ARMY_ORG_WORKSPACE->member_count - 0x5F;
        r = 1;
    }
    return r;
}

/* === Legion capacity and Soldier reserves === */
/*
 * Count Soldier cells in squad. army_org_unpack_workspace and army_org_commit_squad set
 * legion capacity to one plus this count for the commander squad. Each occupied Soldier cell
 * contributes one regardless of group HP.
 */
u8 army_org_count_squad_soldier_slots(u16 squad)
{
    u8 count = 0;
    s32 slot;
    ArmyOrgWorkspace *workspace = army_org_get_workspace();

    for (slot = 0; slot < ARMY_ORG_SQUAD_FORMATION_SLOTS; slot++) {
        /* The ID range test excludes empty cells without consulting HP or status. */
        if (workspace->squads[squad].members[slot] >= ARMY_ORG_SOLDIER_MEMBER_START
            && workspace->squads[squad].members[slot] != ARMY_ORG_EMPTY_SLOT) {
            count++;
        }
    }
    return count;
}

/* Recount occupied slots in legion sq, including its commander. Ignore the cached count. */
u8 army_org_count_legion_squads(u8 sq) {
    u8 n = 0;
    s32 i;
    ArmyOrgLegion *s = &ARMY_ORG_WORKSPACE->legions[sq];
    for (i = 0; i < 5; i++) {
        if (s->squads[i] != 0xFF) {
            n++;
        }
    }
    return n;
}

/*
 * Refill the groups listed at workspace +0x1BEE in order and return the number of reserve
 * Soldiers spent. Each entry supplies a member ID. The loop stops at the count at +0x1DEC or
 * when the reserve runs out.
 */
u16 army_org_replenish_soldiers_from_reserve(u8 *state)
{
    /* The caller passes the menu state. Retail fetches it again for each list test. */
    u16 assigned = 0;
    int index;

    for (index = 0; index < ARMY_ORG_WORKSPACE->list_count_1DEC; index++) {
        u8 member = (ARMY_ORG_WORKSPACE->list_entries + index)->value;
        /* Recompute the headcount from HP. Each group can take up to three Soldiers. */
        u8 shortfall = 3 - func_00040FF4(0, member);
        u8 needed = shortfall;
        /* A shortfall of three means no survivors. Status bit 4 also skips the group. */
        if (needed != 3 && !(D_80191010[member] & 4)) {
            int reserve_count = RESERVE_COUNT;
            u8 available = reserve_count;
            if (available >= needed) {
                /*
                 * A complete refill sets full HP directly, retaining any remainder from
                 * division by 3.
                 */
                g_player_soldier_hp_table[member] = FULL_VALUE;
                assigned += needed;
                RESERVE_COUNT -= shortfall;
            } else if (available != 0) {
                /* For a partial refill, truncate the HP per Soldier before multiplying. */
                g_player_soldier_hp_table[member] += (FULL_VALUE / 3U) * available;
                assigned += available;
                RESERVE_COUNT = 0;
            } else {
                break;
            }
            if (!RESERVE_COUNT) {
                break;
            }
        }
    }
    return assigned;
}
