/*
 * Story dispatch and scripted army changes
 *
 * EventContext at 0x80197B00 tracks the selected program, group, step, instruction
 * cursor and result. The interpreter calls these helpers to change roster membership,
 * stock, class defaults, world map bits and the calendar.
 *
 * For different scripts, review directory 0x3A5668 and rows 65 and 70 in
 * story_event_reload_programs. For promotion rules, edit class_blocks_event_promotion
 * and character_promote_matching_class together. A different stock limit must account
 * for both branches of inventory_add_equipment and the separate 99 check in
 * change_default.
 */

#include "common/types.h"
#include "game/army_org_inventory_menu.h"
#include "game/army_records.h"
#include "game/boot_memory_copy.h"
#include "game/character_equipment_preview.h"
#include "game/class_comparison.h"
#include "game/loader_scene.h"
#include "game/resource_arena.h"
#include "game/story_event_entry.h"

/*
 * field02 marks a pending request. request and field10 are the active and saved
 * masks. The two program addresses at +0x18 and +0x1C lie in pad_18.
 */
typedef struct {
    u8 row, index, field02, phase;
    u16 cursor;
    s16 field06;
    s16 field08;
    u8 pad_0A[2];
    s32 request;
    s32 field10;
    s32 result;
    u8 pad_18[8];
    u32 data20[0x10];
    u16 field60;
    u16 field62;
} EventContext;

#define EVENT_CONTEXT ((EventContext *)0x80197B00U)

typedef struct {
    u16 year;
    u8 month;
    u8 day;
} Date420;

extern EventContext D_80197B00;
extern u8 D_80197B01;
extern u8 D_80197B02;
extern u8 D_80197B03;
extern volatile u16 D_80197B04;
extern s32 D_80197B14;
extern u16 D_80196F60[];
extern s16 D_80197B06;
extern volatile s32 D_80197B0C;
extern int D_80197B10;
extern u8 D_801936A8;
extern s16 D_80197B08;
extern u16 D_8018F1A0;
extern s32 D_80197B18;
extern volatile s32 D_80197B1C;
extern u16 D_80197B60;
extern struct { u8 total_count; u8 pad[3]; } D_80196B03[];
extern u8 D_801936A6;
extern struct { u8 primary_class_id; u8 pad[55]; } D_80193BD1[];
extern u8 D_8018F320;
extern u8 D_8018F321;
extern s16 D_8018F322;
extern u8 D_80196A86[];
extern u8 D_80196A81[];
extern u8 D_80196A93[];
extern CharacterClassRecord D_80187BCC[];
extern struct { u8 secondary_class_id; u8 pad[55]; } D_80193BD2[];
extern Date420 g_calendar_date;
extern u8 D_8019367C[];

void *resource_free(void *resource);
void *func_8009DBB8(void *destination, u32 key);
void *resource_load_decompressed(u32 key);
s32 story_event_run_program(s32 entry);
void func_00023780(void *destination, u32 size);
s32 func_00047a94(void);
s32 story_event_run_world_map_entry(void);
int func_80171B94(void);
void bzero(void *p, s32 n);
void func_80093380(void *destination, u32 bytes);
void inventory_recount_equipped(void);
s32 D_8016B738(s32 a);
s32 D_8016B6FC(s32 a);
void character_delete_record(u8 a, u8 b);
s32 calendar_increment_day(Date420 *date);
s32 calendar_decrement_day(Date420 *date);
void *func_000016C4(void *p);
u32 D_8009DAF4(u32 id);
void *D_8009DBB8(void *dst, unsigned int id);
u32 func_0000ABE0(const u8 *p);
u32 func_0000A510(u8 *dst, const u8 *src);
void *resource_dma_read(void *, unsigned int);

/* === Entry selection and resumption === */

/*
 * Run the byte sized row and index in phase 2 with a fresh cursor. Restore the
 * caller's context and return the entry's context result. Writes to globals outside
 * EventContext survive the restore.
 */
s32 story_event_run_entry_with_saved_context(s32 row, s32 index)
{
    EventContext saved;
    volatile u8 *status;
    volatile u8 *selection;
    u32 *directory;
    u32 key;
    u8 *program;
    s32 result;

    saved = D_80197B00;
    status = &D_80197B02;
    *status = 0;
    D_80197B03 = 2;
    D_80197B04 = 0;
    /* Keep the row-byte address separate until the context restore. */
    selection = status - 2;
    *selection = row;
    D_80197B01 = index;
    status = selection;

    /*
     * The directory contains resource keys. The program starts with halfword byte
     * offsets relative to its own base.
     */
    directory = func_8009DBB8(0, 0x3A5668);
    key = directory[D_80197B00.row];
    resource_free((u8 *)directory);
    program = resource_load_decompressed(key);
    story_event_run_program((s32)(program + ((u16 *)program)[D_80197B01]));
    resource_free(program);

    /*
     * The interpreter status is discarded. An entry that leaves result alone inherits
     * the saved value.
     */
    result = D_80197B14;
    *(EventContext *)status = saved;
    return result;
}

/*
 * Clear cutscene translations and resume dispatch. Phases 0 and 1 return the selected
 * runner's result. Phase 2 reloads one entry and returns the context result. An
 * unknown phase returns zero.
 */
s32 story_event_resume_dispatch(void)
{
    u32 *resources;
    u32 resource;
    u8 *programs;
    s32 phase;
    volatile u8 *request;

    func_00023780(D_80196F60, 0x200);
    request = &D_80197B02;
    /*
     * Skip the requesting instruction exactly once. World map entry selection resets
     * the cursor again.
     */
    if (*request != 0) {
        u16 cursor = D_80197B04;
        *request = 0;
        D_80197B04 = cursor + 1;
    }

    phase = D_80197B03;
    switch (phase) {
    case 0:
    case 1:
        /* A nonzero primary directory index selects group dispatch. */
        if (D_80197B06 != 0) {
            return func_00047a94();
        }
        return story_event_run_world_map_entry();

    case 2:
        resources = func_8009DBB8(0, 0x3A5668);
        resource = resources[D_80197B00.row];
        resource_free((u8 *)resources);
        programs = resource_load_decompressed(resource);
        story_event_run_program((s32)(programs + ((u16 *)programs)[D_80197B01]));
        resource_free(programs);
        return EVENT_CONTEXT->result;

    default:
        return 0;
    }
}

/*
 * Start phase 0 with the signed low halfword of request_mask. Save a second copy for
 * phase 1. Return the group runner's value or the world map result when field06 is
 * zero.
 */
s32 func_0004813C(s32 request_mask)
{
    s32 request;
    s32 active;

    active = D_80197B06;
    request_mask = (s16)request_mask;
    /* Individual addresses prevent KMC from hoisting the context base. */
    *(s32 *)0x80197B10 = request_mask;
    *(s32 *)0x80197B0C = request_mask;
    *(s8 *)0x80197B03 = 0;
    if (active != 0) {
        request = D_80197B0C;
        *(s8 *)0x80197B02 = 0;
        /*
         * Use the lowest set bit among bits 0 through 5. With none set, the row byte
         * keeps its previous value.
         */
        if (request & 1) {
            *(s8 *)0x80197B00 = 0;
        } else if (request & 2) {
            *(s8 *)0x80197B00 = 1;
        } else if (request & 4) {
            *(s8 *)0x80197B00 = 2;
        } else if (request & 8) {
            *(s8 *)0x80197B00 = 3;
        } else if (request & 0x10) {
            *(s8 *)0x80197B00 = 4;
        } else if (request & 0x20) {
            *(s8 *)0x80197B00 = 5;
        }
        *(s8 *)0x80197B01 = 0;
        *(s16 *)0x80197B04 = 0;
        return func_00047a94();
    } else {
        *(s16 *)0x80197B04 = 0;
        return story_event_run_world_map_entry();
    }
}

/*
 * Use state for both masks and start phase 1 at row slot0 and step slot1, each
 * narrowed to a byte. Clear pending and cursor and discard the runner's return value.
 */
void story_event_start_group_at_step(short state, int slot0, int slot1)
{
    D_80197B10 = state;
    D_80197B0C = state;
    D_80197B03 = 1;
    D_80197B00.row = slot0;
    D_80197B01 = slot1;
    D_80197B02 = 0;
    D_80197B04 = 0;
    func_80171B94();
}

/* === Program lifetime === */

/*
 * Clear the full context and directory selector D_801936A8. This call does not free
 * the program buffers first.
 */
void story_event_reset_context(void)
{
    bzero(&D_80197B00, sizeof(EventContext));
    D_801936A8 = 0;
}

/*
 * Clear the scene ID, release both programs and load replacements. D_801936A8 selects
 * the reset policy and secondary directory row. The primary key always comes from the
 * resulting field06.
 */
void story_event_reload_programs(void)
{
    volatile s32 *primary = &D_80197B18;
    u8 *old_primary = (u8 *)*primary;
    EventContext saved;
    EventContext *context;
    s32 field08;
    /* Ordered directory reads keep each branch complete before its free_slot. */
    volatile u32 *directory;
    u32 primary_key;
    u32 secondary_key;

    D_8018F1A0 = 0;
    resource_free(old_primary);
    resource_free((u8 *)D_80197B1C);
    field08 = D_80197B08;
    /*
     * The complement test recognizes -1. Together the tests preserve 1 and -1 and
     * replace all other values with -1.
     */
    if ((field08 != 1) & (~field08 != 0)) {
        D_80197B08 = -1;
    }

    if (D_801936A8 != 0) {
        /*
         * With a pending request, reuse the current context including its primary
         * index. Otherwise retain only field08, field60 and the 64 bytes at +0x20
         * across the clear.
         */
        if (D_80197B02 == 0) {
            s16 saved_field08;
            u16 saved_field60;

            saved = *(EventContext *)((u8 *)primary - 0x18);
            context = &D_80197B00;
            func_80093380(context, sizeof(*context));
            saved_field08 = saved.field08;
            saved_field60 = saved.field60;
            D_80197B08 = saved_field08;
            D_80197B60 = saved_field60;
            func_80080998(context->data20, saved.data20, sizeof(saved.data20));
            D_80197B06 = D_801936A8;
        }
        directory = func_8009DBB8(0, 0x3A5668);
        primary_key = directory[D_80197B06];
        /*
         * The nonzero selector path pairs the primary program with directory entry
         * 65.
         */
        secondary_key = directory[65];
        resource_free((u8 *)directory);
    } else {
        /*
         * A zero selector always resets, even when pending. Preserve field08 and
         * data20 but drop field60. The resulting directory pair is 0 and 70.
         */
        saved = *(EventContext *)((u8 *)primary - 0x18);
        context = &D_80197B00;
        func_80093380(context, sizeof(*context));
        D_80197B08 = saved.field08;
        func_80080998(context->data20, saved.data20, sizeof(saved.data20));
        D_80197B06 = D_801936A8;
        directory = func_8009DBB8(0, 0x3A5668);
        primary_key = directory[D_80197B06];
        secondary_key = directory[70];
        resource_free((u8 *)directory);
    }

    D_80197B18 = (s32)resource_load_decompressed(primary_key);
    D_80197B1C = (s32)resource_load_decompressed(secondary_key);
}

/*
 * Set the signed value at context offset +8. Reload keeps 1 and maps every other
 * value to -1.
 */
void story_event_set_context_halfword_08(short value)
{
    EVENT_CONTEXT->field08 = value;
}

/* === Promotion exclusions and squad removal === */

/*
 * Return 1 for secondary class IDs 0x24, 0x25 and 0x2D through 0x30, else 0. The
 * promotion loop tests the current secondary class before changing either class ID.
 */
inline s32 class_blocks_event_promotion(u8 class_id)
{
    s32 result = 0;
    if ((u8)(class_id - 0x2D) < 2 || class_id == 0x2F || (u8)(class_id - 0x24) < 2 || class_id == 0x30) {
        result = 1;
    }
    return result;
}

/*
 * Search 30 squads for character_index. Clear deployment bit 0x04 on a match. A
 * nonleader loses both member and position bytes. A leader instead clears squad bit
 * 0x01 and may trigger legion cleanup.
 */
static void army_remove_character_from_squads(u8 character_index)
{
    s16 unit_index, slot;
    /* If no squad matches, the legion pass still searches for squad 0. */
    s16 selected_unit = 0;
    for (unit_index = 0; unit_index < 30; ++unit_index) {
        for (slot = 0; slot < 5; ++slot) {
            if (g_squad_records[unit_index].members[slot] == character_index) {
                g_squad_records[unit_index].flags &= ~4;
                if (slot != 0) {
                    g_squad_records[unit_index].members[slot] = 0;
                    g_squad_records[unit_index].positions[slot] = 0;
                    return;
                }
                g_squad_records[unit_index].flags &= ~1;
                /*
                 * Slot 0 stays populated. Bit 0x02 saves this squad for the legion
                 * pass and breaks only the member loop.
                 */
                if (g_squad_records[unit_index].flags & 2) {
                    selected_unit = unit_index;
                    break;
                }
                return;
            }
        }
    }
    /*
     * Check six legions of five squads. A slot 0 match clears bit 0x01 and ends the
     * search.
     */
    for (unit_index = 0; unit_index < 6; ++unit_index) {
        for (slot = 0; slot < 5; ++slot) {
            if (g_legion_records[unit_index].squads[slot] == selected_unit) {
                g_legion_records[unit_index].flags &= ~4;
                if (slot == 0) {
                    g_legion_records[unit_index].flags &= ~1;
                    return;
                }
                /*
                 * Close a nonleader gap, put 0xFF in the last slot and continue with
                 * the next legion.
                 */
                for (; slot < 4; ++slot) {
                    g_legion_records[unit_index].squads[slot] = g_legion_records[unit_index].squads[slot + 1];
                }
                g_legion_records[unit_index].squads[slot] = 0xFF;
                break;
            }
        }
    }
}

/* === Equipment stacks and available stock === */

/*
 * Add amount to equipment id. Ignore id zero and the third argument. For any nonzero
 * ID, recount assignments even if the table is full and insertion fails.
 */
void inventory_add_equipment(u16 id, s32 amount, s32 unused)
{
    u16 i;
    u16 free_slot = 0xFFFF;
    if (id == 0) {
        return;
    }
    for (i = 0; i < EQUIPMENT_INVENTORY_CAPACITY; i++) {
        if (g_equipment_inventory[i].equipment_id == id) {
            /*
             * Narrow the sum before testing the limit of 100. With 98 in stock,
             * adding 3 gives 99 after the cap, but adding 160 wraps to 2 first.
             */
            u8 total = D_80196B03[i].total_count + amount;
            D_80196B03[i].total_count = total;
            if (total >= EQUIPMENT_INVENTORY_STACK_LIMIT) {
                D_80196B03[i].total_count = EQUIPMENT_INVENTORY_MAX_STACK;
            }
            break;
        }
        /*
         * Remember the first empty slot while continuing to look for an existing
         * stack.
         */
        if (g_equipment_inventory[i].equipment_id == 0 && free_slot == 0xFFFF) {
            free_slot = i;
        }
    }
    if (i >= EQUIPMENT_INVENTORY_CAPACITY) {
        if (free_slot != 0xFFFF) {
            g_equipment_inventory[free_slot].equipment_id = id;
            /*
             * A new stack takes the low byte of amount directly, even if it exceeds
             * 99.
             */
            D_80196B03[free_slot].total_count = amount;
        }
    }
    inventory_recount_equipped();
}

/*
 * Return total minus assigned for a byte item ID, or 0 outside the 40 item slots. The
 * difference can be negative.
 */
s32 inventory_get_available_item_count(u8 id)
{
    u16 slot = D_8016B738(id);
    if (slot < 40) {
        return g_item_inventory[slot].field03 - g_item_inventory[slot].field02;
    }
    return 0;
}

/*
 * Return total minus equipped for a halfword equipment ID, or 0 outside the 0x116
 * slots. There is no lower clamp.
 */
s32 inventory_get_available_equipment_count(u16 id)
{
    u16 slot = D_8016B6FC(id);
    if (slot < EQUIPMENT_INVENTORY_CAPACITY) {
        return g_equipment_inventory[slot].total_count - g_equipment_inventory[slot].equipped_count;
    }
    return 0;
}

/*
 * Look up a halfword item ID and return its full count including assignments, or zero
 * for a missing slot.
 */
u8 inventory_get_item_total_count(u16 id)
{
    u16 slot = D_8016B738(id);
    if (slot < 40) {
        return g_item_inventory[slot].field03;
    }
    return 0;
}

/*
 * Look up id in equipment, then read field03 from the item table at that slot. Return
 * 0 on a failed equipment range check.
 */
u8 func_000488cc(u16 id)
{
    u16 slot = D_8016B6FC(id);
    if (slot < EQUIPMENT_INVENTORY_CAPACITY) {
        /*
         * The equipment bound also admits slots 40 through 277, beyond the usual item
         * range.
         */
        return g_item_inventory[slot].field03;
    }
    return 0;
}

/* === Roster requests === */

/*
 * Extract two bits from D_801936A6. Indices 0 through 3 select successive pairs
 * starting at the low end.
 */
static u8 func_0004890C(u8 i)
{
    return (D_801936A6 >> (i * 2)) & 3;
}

/*
 * Cancel the previous request. Mode 1 removes all player rows whose primary class is
 * equivalent to the low byte of val. Other modes queue a request derived from kind,
 * extra and the low halfword of val for func_0024A1E0.
 */
void army_remove_class_or_queue_roster_request(s32 mode, s32 kind, s32 val, u8 extra)
{
    u8 *state_mode = &D_8018F320;
    u16 character_index;
    *state_mode = 0;
    if (mode == 1) {
        /* Removal includes row 0 and applies no secondary class exclusion. */
        for (character_index = 0; character_index < 100; character_index++) {
            if (class_ids_are_equivalent(D_80193BD1[character_index].primary_class_id, val) == 1) {
                army_remove_character_from_squads(character_index);
                character_delete_record(0, character_index);
            }
        }
    } else {
        /*
         * Request 4 transfers a scenario squad. Requests 1 and 3 call func_00249A14
         * with final arguments 1 and 0 respectively.
         */
        if (kind == 0) {
            *state_mode = 1;
        } else if (kind == 2) {
            *state_mode = 4;
        } else {
            *state_mode = 3;
        }
        D_8018F322 = val;
        D_8018F321 = extra;
    }
}

/* === Packed world map state === */

/*
 * Replace the kind of one based node number. Four nodes share a byte. Supply value 0
 * through 3 since the incoming bits are shifted without a width mask.
 */
void world_map_set_node_kind(u8 number, u8 value)
{
    s32 index = number - 1;
    s32 shift;
    u8 current = D_80196A86[index / 4];
    /* Node 1 uses bits 0 and 1. Node 4 uses bits 6 and 7. */
    shift = (index & 3) * 2;
    current &= ~(3 << shift);
    D_80196A86[index / 4] = current | (value << shift);
}

/*
 * Write a one based path flag in D_80196A81. Pass 0 or 1 because higher bits of value
 * can also set adjacent paths.
 */
void world_map_set_path_flag(u8 number, u8 value)
{
    s32 index = number - 1;
    u32 current = D_80196A81[index / 8];
    s32 shift = index & 7;
    s32 cleared = current & ~(1 << shift);

    D_80196A81[index / 8] = cleared | (value << shift);
}

#define NUMBERED_FLAGS ((u8 *)0x80196A81)

/* Return 0 or 1 for the path selected by the low byte of number, starting at path 1. */
s32 world_map_test_path_flag(s32 number)
{
    s32 bit = (u8)number - 1;

    return (NUMBERED_FLAGS[bit / 8] >> (bit & 7)) & 1;
}

/*
 * Write one node marker in D_80196A93 using a one based number and a value of 0 or 1.
 * Markers have their own bit array.
 */
void world_map_set_node_marker(u8 number, u8 value)
{
    s32 index = number - 1;
    s32 cleared = D_80196A93[index / 8] & ~(1 << (index & 7));

    D_80196A93[index / 8] = cleared | (value << ((number - 1) & 7));
}

/* === Class defaults and promotion === */

/*
 * Decrement the equipped count for item. This assumes a valid slot and a positive
 * count. Neither the lookup result nor the byte decrement is guarded.
 */
static inline void remove_equipped(u16 item)
{
    g_equipment_inventory[(u16)inventory_find_equipment_index(item)].equipped_count--;
}

/*
 * For a changed default, release one old assignment and add one new assignment.
 * Increase the new total only below 99. Equal IDs leave both counts alone.
 */
static inline void change_default(u16 old_item, u16 new_item)
{
    InventoryEntry *entry;
    u16 index;
    s32 i;
    if (old_item == new_item) return;
    /* Unlike the explicit slot checks, this path passes even an old ID of zero. */
    remove_equipped(old_item);
    index = inventory_find_equipment_index(new_item);
    /*
     * On a 0x1FF miss, initialize the first empty row. If there is none, index
     * remains 0x1FF for the stores below.
     */
    if (index == EQUIPMENT_INVENTORY_NOT_FOUND) {
        for (i = 0; i < EQUIPMENT_INVENTORY_CAPACITY; ++i) {
            entry = &g_equipment_inventory[i];
            if (!entry->equipment_id) {
                index = i;
                entry->equipment_id = new_item;
                entry->total_count = 0;
                entry->equipped_count = 0;
                break;
            }
        }
    }
    entry = &g_equipment_inventory[index];
    /*
     * A stack already at 99 still gains an assignment, so available stock may
     * decrease.
     */
    if (entry->total_count < 99) ++entry->total_count;
    ++entry->equipped_count;
}

/*
 * Clear the character's four explicit equipment slots and adjust each default using
 * adjacent class records. Both addresses use the primary class ID already in the row.
 */
static inline void replace_default_equipment(CharacterRecord *character)
{
    /*
     * D_80187BCC starts one 0x48 byte record before g_class_records. For new primary
     * p, these reads use class rows p minus 1 and p. No previous primary ID is saved
     * here.
     */
    CharacterClassRecord *old_class = &D_80187BCC[character->primary_class_id];
    CharacterClassRecord *new_class = (D_80187BCC + 1) + character->primary_class_id;
    if (character->equipment_slot_0) remove_equipped(character->equipment_slot_0);
    if (character->equipment_slot_1) remove_equipped(character->equipment_slot_1);
    if (character->equipment_slot_2) remove_equipped(character->equipment_slot_2);
    if (character->equipment_slot_3) remove_equipped(character->equipment_slot_3);
    character->equipment_slot_0 = 0;
    character->equipment_slot_1 = 0;
    character->equipment_slot_2 = 0;
    character->equipment_slot_3 = 0;
    /*
     * Compare corresponding slots independently after removing all explicit
     * assignments.
     */
    change_default(old_class->default_equipment_slot_0, new_class->default_equipment_slot_0);
    change_default(old_class->default_equipment_slot_1, new_class->default_equipment_slot_1);
    change_default(old_class->default_equipment_slot_2, new_class->default_equipment_slot_2);
    change_default(old_class->default_equipment_slot_3, new_class->default_equipment_slot_3);
}

/*
 * Apply the default replacement to one character and update equipment counts in
 * place.
 */
static void character_replace_default_equipment(CharacterRecord *character)
{
    replace_default_equipment(character);
}

/*
 * For every eligible player row from 1 through 99, replace both class IDs and update
 * equipment. Eligibility uses primary equivalence to matching_class and the current
 * secondary exclusion list. Level, experience and stats are unchanged.
 */
void character_promote_matching_class(u8 matching_class, u8 secondary_class, u8 primary_class)
{
    u8 character_index;
    for (character_index = 1; character_index < 100; character_index++) {
        /*
         * There is no separate occupied row test. A matching_class of zero can match
         * a zero primary ID.
         */
        if (class_blocks_event_promotion(D_80193BD2[character_index].secondary_class_id) == 0) {
            if (class_ids_are_equivalent(D_80193BD1[character_index].primary_class_id, matching_class) == 1) {
                /*
                 * Opcode 0x22 supplies secondary in the low byte and primary in the
                 * high byte of its first word.
                 */
                D_80193BD2[character_index].secondary_class_id = secondary_class;
                D_80193BD1[character_index].primary_class_id = primary_class;
                character_replace_default_equipment(&g_player_character_records[character_index].record);
            }
        }
    }
}

/* === Legion setup and calendar jumps === */

/*
 * Initialize the first LegionRecord with number, flags and formation set to 1. Its
 * squad list is 0 followed by four 0xFF bytes. Movement comes from squad 0 or 30.
 */
void legion_init_first_event_record(void)
{
    u8 *descriptor;
    SquadRecord *record;
    u8 unit_index;
    u8 member_index;
    u8 pad_index;

    /*
     * The first legion starts 0x838 bytes before the squads. Clearing 11 bytes also
     * sets the first squad slot and field_07 to zero.
     */
    descriptor = (u8 *)g_squad_records - 0x838;
    func_00023780(descriptor, 11);
    for (unit_index = 0; unit_index < 30; unit_index++) {
        for (member_index = 0; member_index < 5; member_index++) {
            /*
             * Every iteration checks squad 0 for member ID 1. A hit stops at
             * unit_index 0 and a miss exhausts the loop at 30.
             */
            if (g_squad_records[0].members[member_index] == 1) {
                break;
            }
        }
        if (member_index < 5) {
            break;
        }
    }
    record = &g_squad_records[unit_index];
    /* KMC emits the empty five-iteration loop before writing the descriptor. */
    for (pad_index = 0; pad_index < 5; pad_index++) {
    }
    descriptor[0] = 1;
    descriptor[1] = 1;
    descriptor[3] = 0xFF;
    descriptor[4] = 0xFF;
    descriptor[5] = 0xFF;
    descriptor[6] = 0xFF;
    descriptor[8] = 1;
    /*
     * Copy only the selected squad's movement byte. Its index never replaces
     * descriptor[2].
     */
    descriptor[9] = record->field_18;
    descriptor[10] = 0xA;
}

/*
 * Shift g_calendar_date by signed days. For nonnegative days, run row 0x43 entry 3
 * once immediately and again after each forward step, for days + 1 calls. Negative
 * shifts run no entry.
 */
void calendar_shift_days_with_story_events(s16 days)
{
    s16 i;
    if (days >= 0) {
        story_event_run_entry_with_saved_context(0x43, 3);
        for (i = 0; i < days; i++) {
            /*
             * The story call still runs when the terminal date prevents the
             * increment.
             */
            calendar_increment_day(&g_calendar_date);
            story_event_run_entry_with_saved_context(0x43, 3);
        }
    } else {
        /*
         * The initial increment and the stop at 1 give one backward step per day
         * requested.
         */
        for (days++; days != 1; days++) {
            calendar_decrement_day(&g_calendar_date);
        }
    }
}

/* === Scene and table lookups === */

/*
 * Use resource as an index into directory 0x19A8804 and decode the selected data.
 * Return the final full word's low byte if its high byte is 0xFF, otherwise 0. Free
 * both buffers before returning.
 */
s32 story_event_read_scene_trailer_code(s32 resource)
{
    s32 *data;
    s32 *decoded;
    data = resource_alloc_tree_scan(D_8009DAF4(0x19A8804));
    D_8009DBB8(data, 0x19A8804);
    resource *= (s32)sizeof(*data);
    resource += (s32)data;
    resource = *(s32 *)resource;
    func_000016C4(data);
    data = resource_alloc_tree_scan(D_8009DAF4(resource));
    D_8009DBB8(data, resource);
    /* Here resource changes from a resource key to a decoded byte count. */
    resource = (s32)func_0000ABE0((const u8 *)data);
    decoded = resource_alloc_tree_scan(resource);
    func_0000A510((u8 *)decoded, (const u8 *)data);
    /*
     * Integer division skips trailing partial bytes and assumes at least one full
     * word.
     */
    resource = decoded[resource / 4 - 1];
    func_000016C4(data);
    func_000016C4(decoded);
    if ((resource & 0xFF000000) == 0xFF000000) {
        return resource & 0xFF;
    }
    return 0;
}

/* Return 1 if value equals any of the first five bytes at D_8019367C, otherwise 0. */
s32 func_00049390(u8 value)
{
    u8 i;
    for (i = 0; i < 5; i++) {
        if (D_8019367C[i] == value) {
            return 1;
        }
    }
    return 0;
}

/*
 * Find the first occurrence of key in resource 0x01A8E7AE. Write the group and offset
 * to the two output halfwords, leaving both results zero on a miss.
 */
void func_000493d4(u16 *out_group, u16 *out_offset, u8 key)
{
    u16 *offsets = resource_dma_read(0, 0x01A8E7AE);
    u16 group = 0;
    u16 offset = 0;
    /* The initial offset counts halfwords from the table base to the entry list. */
    u16 *entries = offsets + offsets[0];
    u16 i, j;

    for (i = 0; entries[i] != 0xFFFF; ++i) {
        if (key == entries[i]) {
            /*
             * Stop at the first boundary strictly beyond i relative to the start of
             * entries, or at the 0xFFFF sentinel.
             */
            for (j = 0; offsets[j] != 0xFFFF; ++j) {
                if (i < offsets[j] - offsets[0]) {
                    break;
                }
            }
            /*
             * Use the preceding group number but subtract the current raw boundary,
             * even when it is 0xFFFF. Both results narrow to 16 bits.
             */
            group = j - 1;
            offset = i - offsets[j];
            break;
        }
    }
    resource_free(offsets);
    *out_group = group;
    *out_offset = offset;
}
