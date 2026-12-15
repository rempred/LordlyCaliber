/*
 * Build the stage MapUnit pool from squad records, restore saved units and
 * reconcile the rosters after defeats or stage exit. A squad index selects
 * both g_squad_records and a unit in g_map_unit_pool. A LegionRecord holds
 * five such indices, with the anchor at slot zero and 0xFF for a vacancy.
 *
 * For movement edits, check the squad number overrides before changing the
 * shared class priority table. For roster edits, compare the in-stage slot
 * replacements with the separate HP and capacity checks at stage exit.
 * Squad deployment, unit activity and eligibility for recovery are separate.
 */

#include "common/bcopy.h"
#include "game/stage_map_camera_pointer.h"
#include "common/types.h"
#include "game/army_org_inventory_menu.h"
#include "game/army_records.h"
#include "game/character_record.h"
#include "game/map_unit.h"
#include "game/stage_map_overlay_load.h"
#include "game/stage_map_selection.h"
#include "game/unit_cleanup.h"
#include "game/unit_record_lookup.h"

typedef struct {
    u32 high : 24;
    u32 b7 : 1;
    u32 b6 : 1;
    u32 b5 : 1;
    u32 b4 : 1;
    u32 b3 : 1;
    u32 b2 : 1;
    u32 b1 : 1;
    u32 b0 : 1;
} UnitFlagBits;

/* Word-aligned copy extents observed in this body; no field meanings implied. */
typedef struct { MapUnit units[50]; } MapUnitPoolCopy;

typedef struct { u32 words[184]; } StageSiteStateCopy;

typedef struct {
    u8 byte_00;
    u8 pad_01[3];
    float floats_04[5];
    u32 words_18[2];
    u32 runtime_20[2];
    float floats_28[10];
    u32 words_50[10];
    u8 bytes_78[17];
    u8 rows_89[16][10];
    u8 pad_129;
} SuspendStageState;

typedef struct { u32 words[22]; } MapUnitTemplateCopy;

typedef struct {
    u8 reserved[0xA8];
    void *allocation;
    u8 tail[0x14];
} StageUnit;

typedef struct RuntimeUnit RuntimeUnit;

extern u8 D_801F0BD8[];
extern u8 D_801F0C3C;
extern u8 D_8018F481;
extern u8 D_801971F1[][25];
extern u16 D_8019532C[];
extern u16 g_player_soldier_hp_table[];
extern MapUnitPoolCopy g_map_unit_pool;
extern MapUnit suspend_records_801910F0[50];
extern StageSiteStateCopy D_801F0D90;
extern SuspendStageState suspend_state_801936E8;
extern MapUnitTemplateCopy D_80193B60;
extern s32 D_801951A8;
extern u8 D_801977F6[];
extern u8 D_801F1038;
extern u8 D_801F365D;
extern u16 D_801953F4[120];
extern u8 D_801974DE[];
extern u8 D_801969B9[];
extern u8 D_801969BA[];
extern u8 D_801969BC[];
extern u8 D_801969BD[];
extern u8 D_80195480[];

extern int army_resolve_squad_movement_type(u8, u8, u8, u8, u8);
extern s32 func_0005c110(s32);
extern void stage_update_day_night_class_forms(s32);
extern void *resource_free(void *resource);
extern s32 map_unit_find_legion_slot(void *unit);
extern u32 stage_map_calc_squad_item_capacity(s32 source_word);

/* === Background recovery === */

/* Rebuild character marks for empty, zero-HP and assigned rows. */
void stage_rebuild_character_recovery_exclusions(void)
{
    int character_index;
    int member_slot;
    int member_index;
    int source_index;

    /*
     * The first 100 marks belong to player characters. D_801F0C3C starts
     * the second set of 100. Reserve index zero in each set. A zero mark
     * allows stage_update_units_fatigue_and_recovery to restore up to 4 HP
     * and remove up to 4 fatigue when its rotating scan reaches the row.
     */
    bzero(D_801F0BD8, 200);
    D_801F0BD8[0] |= 1;
    D_801F0C3C |= 1;
    for (character_index = 1; character_index < 100; character_index++) {
        if (g_player_character_records[character_index].record.secondary_class_id == 0)
            D_801F0BD8[character_index] |= 1;
        if (g_player_character_records[character_index].record.hp == 0)
            D_801F0BD8[character_index] |= 1;
    }
    for (character_index = 1; character_index < 100; character_index++) {
        if (g_scenario_character_records[character_index].secondary_class_id == 0)
            /* This address form preserves the retail indexed symbol load. */
            (*(u8 *)((unsigned int)&D_801F0C3C + character_index)) |= 1;
        if (g_scenario_character_records[character_index].hp == 0)
            (*(u8 *)((unsigned int)&D_801F0C3C + character_index)) |= 1;
    }
    /*
     * Assignment to any enabled squad blocks that recovery, even before
     * deployment. Soldier IDs start at 100 and have no character mark.
     */
    for (source_index = 0; source_index < 50; source_index++) {
        if (g_squad_records[source_index].flags & 1) {
            if (source_index < 30) {
                for (member_slot = 0; member_slot < 5; member_slot++) {
                    /* The pinned compiler needs the explicit second member read. */
                    member_index = g_squad_records[source_index].members[member_slot];
                    if (member_index != 0 && (member_index = g_squad_records[source_index].members[member_slot]) < 100)
                        D_801F0BD8[member_index] |= 1;
                }
            } else {
                for (member_slot = 0; member_slot < 5; member_slot++) {
                    member_index = g_squad_records[source_index].members[member_slot];
                    if (member_index != 0 && (member_index = g_squad_records[source_index].members[member_slot]) < 100)
                        (*(u8 *)((unsigned int)&D_801F0C3C + member_index)) |= 1;
                }
            }
        }
    }
}

/* === Squad and legion movement types === */

/* Combine movement types for the members of a source record. */
int stage_squad_get_movement_type(u8 *source_record)
{
    u8 movement_types[5];
    int member_slot;
    unsigned int member_or_class_id;

    /*
     * The override uses the squad number at byte zero. Force type 7
     * for number 31 outside stage 8 and for number 32 on the five stages
     * below. Other cases still go through the shared priority scan.
     */
    if (source_record[0] == 0x1F && D_8018F481 != 8) {
        return 7;
    }
    switch (D_8018F481) {
    case 0x27:
    case 0x2D:
    case 0x2E:
    case 0x2F:
    case 0x3C:
        if (source_record[0] == 0x20) {
            return 7;
        }
        break;
    }
    /*
     * Read the five IDs at +2. Empty slots supply 0, soldiers supply 2,
     * and characters use the secondary class regardless of current HP.
     */
    for (member_slot = 0; member_slot < 5; member_slot++) {
        /* This address form keeps the retail base/index order in addu. */
        member_or_class_id = *(u8 *)((u32)source_record + member_slot + 2);
        if (member_or_class_id == 0) {
            movement_types[member_slot] = 0;
        } else if (member_or_class_id >= 100) {
            movement_types[member_slot] = 2;
        } else {
            /* Squad numbers 31 and above select scenario character records. */
            if (source_record[0] >= 0x1F) {
                member_or_class_id = g_scenario_character_records[member_or_class_id].secondary_class_id;
            } else {
                member_or_class_id = g_player_character_records[member_or_class_id].record.secondary_class_id;
            }
            movement_types[member_slot] = g_class_records[member_or_class_id].movement_type;
        }
    }
    /* The first match in the seven entry priority table wins. The fallback is 7. */
    return (u8)army_resolve_squad_movement_type(movement_types[0], movement_types[1], movement_types[2], movement_types[3], movement_types[4]);
}

/*
 * Return the legion's movement type by applying the same priority scan
 * to its five squad types. A vacant slot contributes zero. Occupied slots
 * are resolved from the current roster, bypassing the squad's cached byte.
 */
u8 stage_legion_get_movement_type(u8 *record)
{
    u8 values[5];
    int i;
    unsigned int value;

    for (i = 0; i < 5; i++) {
        /* Preserve the retail base/index order in the address addition. */
        value = *(u8 *)((u32)record + i + 2);
        if (value == 0xFF)
            values[i] = 0;
        else
            values[i] = stage_squad_get_movement_type((u8 *)&g_squad_records[value]);
    }
    return army_resolve_squad_movement_type(values[0], values[1], values[2], values[3], values[4]);
}

/* === Rebuilding membership and deployment === */

/*
 * Refresh enabled legions after the unit pointers are rebuilt. Match each
 * squad by side and index, then copy the anchor's deployment to the legion.
 */
static void func_00129268(void)
{
    s32 row_index;

    for (row_index = 0; row_index < g_map_unit_active_count; row_index++) {
        MapUnit *unit = g_map_unit_ptrs[row_index];
        UnitFlagBits *bits = (UnitFlagBits *)&unit->flags;
        /*
         * Clear stale membership and anchor bits on wakeable, inactive units.
         * D_801971F1 indexes the flags byte of each 25 byte squad record.
         */
        if (bits->b4) {
            if (!bits->b0) {
                bits->b6 = 0;
                bits->b7 = 0;
                D_801971F1[unit->squad_index][0] &= ~2;
            }
        }
    }

    row_index = 0;
    do {
        LegionRecord *row = &g_legion_records[row_index];
        /* One real counter is reused by the mutually exclusive unit scans.
         * Sharing its scope preserves the pinned compiler's register allocation. */
        s32 unit_index;
        u8 values[5];
        s32 slot;

        if (row->flags & 1) {

            for (slot = 0; slot < 5; slot++) {
                u8 member_id = row->squads[slot];
                if (member_id == 0xFF) {
                    values[slot] = 0;
                } else {
                    values[slot] = stage_squad_get_movement_type((u8 *)&g_squad_records[member_id]);
                }
            }
            row->move_type = army_resolve_squad_movement_type(values[0], values[1], values[2],
                                           values[3], values[4]);

            /* Legion flag 0x80 clear selects units with the player bit (0x08). */
            if (!(row->flags & 0x80)) {
                register s32 scan_slot;
                for (scan_slot = 0; scan_slot < 5; scan_slot++) {
                    s32 member_id = row->squads[scan_slot];
                    if (member_id == 0xFF) {
                        continue;
                    }
                    for (unit_index = 0; unit_index < g_map_unit_active_count; unit_index++) {
                        MapUnit *unit = g_map_unit_ptrs[unit_index];
                        u32 flags = unit->flags;
                        if (!(flags & 8) || unit->squad_index != member_id) {
                            continue;
                        }
                        /*
                         * All members get 0x40. Only slot zero also gets
                         * 0x80 and the squad anchor flag 0x02.
                         */
                        unit->flags = flags | 0x40;
                        if (scan_slot == 0) {
                            unit->flags = flags | 0xC0;
                            D_801971F1[unit->squad_index][0] |= 2;
                            if (D_801971F1[unit->squad_index][0] & 4) {
                                row->flags |= 4;
                            } else {
                                row->flags &= ~4;
                            }
                        } else {
                            D_801971F1[unit->squad_index][0] &= ~2;
                        }
                        break;
                    }
                }
            } else {
                register s32 scan_slot;
                for (scan_slot = 0; scan_slot < 5; scan_slot++) {
                    s32 member_id = row->squads[scan_slot];
                    if (member_id == 0xFF) {
                        continue;
                    }
                    for (unit_index = 0; unit_index < g_map_unit_active_count; unit_index++) {
                        MapUnit *unit = g_map_unit_ptrs[unit_index];
                        u32 flags = unit->flags;
                        /* The other side uses the opposite player bit test. */
                        if ((flags & 8) || unit->squad_index != member_id) {
                            continue;
                        }
                        unit->flags = flags | 0x40;
                        if (scan_slot == 0) {
                            unit->flags = flags | 0xC0;
                            D_801971F1[unit->squad_index][0] |= 2;
                            if (D_801971F1[unit->squad_index][0] & 4) {
                                row->flags |= 4;
                            } else {
                                row->flags &= ~4;
                            }
                        } else {
                            D_801971F1[unit->squad_index][0] &= ~2;
                        }
                        break;
                    }
                }
            }
        }
        row_index++;
    } while (row_index < 10);
}

/* === Unit initialization and saved state === */

/* Seed a runtime unit from its source record and check its members' HP. */
void map_unit_init_from_squad(int squad_source_index)
{
    SquadRecord *source_record;
    MapUnit *object;
    u32 flags = 0;
    int has_member_with_hp;
    int first_member_unavailable;
    int uses_scenario_roster;
    int member_slot;
    int member_index;
    int member_hp;

    source_record = &g_squad_records[squad_source_index];
    /* Clear squad deployment even if the source is disabled. */
    source_record->flags &= 0xFB;
    object = &g_map_unit_pool.units[squad_source_index];
    bzero(object, sizeof(*object));
    has_member_with_hp = 0;
    first_member_unavailable = 0;
    /* The source index selects the HP tables independently of the side flag. */
    uses_scenario_roster = squad_source_index >= 30;
    if (source_record->flags & 1) {
        for (member_slot = 0; member_slot < 5; member_slot++) {
            u8 *member_entry = (u8 *)source_record + member_slot;
            member_index = member_entry[2];
            if (member_index != 0) {
                /*
                 * Soldier HP tables accept the full member ID. Remove a
                 * dead soldier from the squad but retain dead character IDs.
                 */
                if (member_index >= 100) {
                    if (uses_scenario_roster)
                        member_hp = D_8019532C[member_index];
                    else
                        member_hp = g_player_soldier_hp_table[member_index];
                    if (member_hp != 0)
                        has_member_with_hp = 1;
                    else
                        member_entry[2] = 0;
                } else {
                    if (uses_scenario_roster)
                        member_hp = g_scenario_character_records[member_index].hp;
                    else
                        member_hp = g_player_character_records[member_index].record.hp;
                    if (member_hp != 0)
                        has_member_with_hp = 1;
                }
                /*
                 * An empty first slot skips this test. Only a present first
                 * member with zero HP suppresses 0x100, even if others live.
                 */
                if ((member_slot == 0) && (has_member_with_hp == 0))
                    first_member_unavailable = 1;
            }
        }
    }
    /*
     * Any HP makes the unit wakeable. Seed moving and 0x20 but leave
     * active clear. Squad flag 0x80 suppresses both player and 0x20.
     */
    if (has_member_with_hp)
        flags |= 0x10;
    if (!first_member_unavailable)
        flags |= 0x100;
    flags |= 0x40020;
    if (!(source_record->flags & 0x80))
        flags |= 8;
    else
        flags &= ~0x20;
    /* Retail performs these ordered field resets after clearing the full object. */
    object->flags = flags;
    object->squad_index = squad_source_index;
    object->pos[0] = 0;
    object->pos[1] = 0;
    object->pos[2] = 0;
    object->map_cell = 0;
    object->angle = 0;
    object->target_angle = 0;
    object->field_20 = 0;
    object->word_24 = 0;
    object->waypoint_pos[0] = 0;
    object->waypoint_pos[1] = 0;
    object->waypoint_pos[2] = 0;
    object->floats_34[0] = 0;
    object->floats_34[1] = 0;
    object->floats_34[2] = 0;
    object->floats_34[3] = 0;
    object->floats_34[4] = 0;
    object->floats_34[5] = 0;
    object->dest_pos[0] = 0;
    object->dest_pos[1] = 0;
    object->dest_pos[2] = 0;
    object->words_58[0] = 0;
    object->words_58[1] = 0;
    object->words_58[2] = 0;
    object->home_tile = 0;
    object->runtime_68 = 0;
    object->word_6c = 0;
    object->unit_kind = stage_squad_get_movement_type((u8 *)source_record);
    /* Start off site with no requests, request target, tracked unit or pursuit. */
    object->location = -1;
    object->word_78 = 0;
    object->words_7c[0] = -1;
    object->words_7c[1] = -1;
    object->words_7c[2] = -1;
    object->words_7c[3] = 0;
    object->words_7c[4] = 0;
    object->bytes_90[0] = 0;
    object->bytes_90[1] = 0;
    object->bytes_90[2] = 0;
    object->float_94 = 0;
    object->byte_98 = 0;
    object->float_9c = -1.0f;
    object->runtime_a0[0] = 0;
    object->runtime_a0[1] = 0;
    object->runtime_a0[2] = 0;
    object->floats_ac[0] = 0;
    object->floats_ac[1] = 0;
    object->bytes_b4[0] = 0;
    /* No final facing order (0xFF). The halfword at +0xB6 tracks fatigue ticks. */
    object->bytes_b4[1] = 0xFF;
    object->half_b6 = 0;
    object->bytes_b8[0] = 0;
    object->bytes_b8[1] = 0;
    object->eset_node_id = 0;
    object->bytes_bb[0] = 0;
    object->bytes_bb[1] = 0;
    object->bytes_bb[2] = 0;
    object->bytes_bb[3] = 0;
    object->bytes_bb[4] = 0;
}

/* Clear deployment on the unit's source squad. Unit activity is unchanged. */
void map_unit_clear_squad_deployed_flag(void *unit) {
    MapUnit *mapUnit = unit;
    SquadRecord *s = &g_squad_records[mapUnit->squad_index];
    s->flags &= ~4;
}

/* Mark the source squad deployed independently of the unit's active bit. */
void map_unit_set_squad_deployed_flag(const void *unit) {
    const MapUnit *mapUnit = unit;
    SquadRecord *s = &g_squad_records[mapUnit->squad_index];
    s->flags |= 4;
}

/* Restore the 50 unit records and the accompanying 0x2E0 byte block. */
static __inline__ void restore_first_blocks(void)
{
    g_map_unit_pool = *(const MapUnitPoolCopy *)suspend_records_801910F0;
    /* The 0x2E0 transfer spans the stage state and the tables that follow it. */
    D_801F0D90 = *(const StageSiteStateCopy *)&suspend_state_801936E8;
}

/* Restore the iteration bound and the additional 0x58 byte block. */
static __inline__ void restore_last_block(void)
{
    g_map_unit_active_count = D_801951A8;
    *((MapUnitTemplateCopy *)D_8018F58C) = D_80193B60;
}

/*
 * Reseed undeployed player slots. For indices 30 to 49 preserve saved
 * units with either active or wakeable set, even if undeployed.
 */
static __inline__ void select_records(void)
{
    s32 index = 0;
    u8 *unit = (u8 *)&g_map_unit_pool;
    SquadRecord *metadata = g_squad_records;
    for (; index < 50; ++index) {
        if (!(metadata->flags & 4)) {
            if (index < 30 || !(*(u32 *)unit & 0x11))
                map_unit_init_from_squad(index);
        }
        unit += 0xC0;
        metadata++;
    }
}

/* Mirror the result of test 18 into bit 0x02 without disturbing other bits. */
static __inline__ void update_flag(void)
{
    if (func_0005c110(18))
        D_801F365D |= 2;
    else
        D_801F365D &= 0xFD;
}

/*
 * Mode 0 initializes all 50 units. Modes 1, 2, 3, 5 and -1 restore saved
 * state and refresh undeployed slots. Modes 2, 3 and 5 also update bit 0x02.
 * Other modes go straight to pointer, membership and class finalization.
 */
void stage_init_or_restore_map_units(s32 mode)
{
    s32 index;
    s32 count;
    /* Preserve the eight unused bytes in the original 40-byte frame. */
    volatile u32 frame_pad[2];
    s32 metadata_offset;
    u8 *mapping;
    MapUnit **unit_slot;
    u8 *unit;

    if (mode == 0) {
        for (index = 0; index < 50; ++index)
            map_unit_init_from_squad(index);
        g_map_unit_active_count = index;
    } else if (mode == 1) {
        restore_first_blocks();
        restore_last_block();
        select_records();
    } else if ((mode == 2) | (mode == 5)) {
        restore_first_blocks();
        restore_last_block();
        select_records();
        stage_rebuild_character_recovery_exclusions();
        update_flag();
        goto finalize;
    } else if (mode == 3) {
        restore_first_blocks();
        restore_last_block();
        select_records();
        stage_rebuild_character_recovery_exclusions();
        update_flag();
        goto finalize;
    } else if (mode == -1) {
        restore_first_blocks();
        g_map_unit_active_count = D_801951A8;
        /* Only this restore mode can leave the 0x58 byte block in place. */
        if (D_801F1038 == 0)
            *((MapUnitTemplateCopy *)D_8018F58C) = D_80193B60;
        select_records();
    } else {
        goto finalize;
    }
    stage_rebuild_character_recovery_exclusions();

finalize:
    /* The iteration bound includes inactive records. Each MapUnit spans 0xC0 bytes. */
    count = g_map_unit_active_count;
    index = 0;
    if (count > 0) {
        unit_slot = g_map_unit_ptrs;
        unit = (u8 *)&g_map_unit_pool;
        do {
            *unit_slot++ = (MapUnit *)unit;
            unit += 0xC0;
            ++index;
        } while (index < count);
    }
    /*
     * Map enabled sources 30 to 49 with flag 0x80 clear to consecutive
     * values starting at 30. Leave zero for the second pass to fill.
     */
    index = 30;
    count = 0;
    mapping = D_801977F6;
    metadata_offset = 30 * 25;
    do {
        u32 flags = ((u8 *)D_801971F1)[metadata_offset];
        /* Keep the two flag tests as separate guards. */
        if (flags & 1) {
            if (!(flags & 0x80)) {
                *mapping = count + 30;
                ++count;
            } else {
                *mapping = 0;
            }
        } else {
            *mapping = 0;
        }
        ++mapping;
        metadata_offset += 25;
        ++index;
    } while (index < 50);
    index = 30;
    {
        /* This scan has a separate pointer lifetime from the first map pass. */
        u8 *remaining = D_801977F6;
        for (; index < 50; ++index) {
            /* Offset each remaining original index by the first pass count. */
            if (*remaining == 0)
                *remaining = index + count;
            ++remaining;
        }
    }
    func_00129268();
    stage_update_day_night_class_forms(2);
}

/* === Stage exit === */

/*
 * Release movement data and the list at +0xA8 on each runtime unit.
 * Clear scenario characters 1 through 98, 120 soldier HP entries, the
 * 20 upper squad rows and every legion marked with side bit 0x80.
 */
void stage_cleanup_runtime_units_and_enemies(void)
{
    s32 index;
    u8 *character_bytes;
    u8 *status_flags;
    s32 offset;
    u32 address;
    LegionRecord *last_record;

    for (index = 0; index < g_map_unit_active_count; index++) {
        MapUnit *unit = g_map_unit_ptrs[index];
        void *allocation;

        func_0010746C(unit);
        allocation = ((StageUnit *)unit)->allocation;
        if (allocation != 0) {
            resource_free(allocation);
        }
        bzero(unit, sizeof(*unit));
    }

    index = 1;
    /* An integer base preserves the shared address before both byte offsets.
       Pointer CSE instead folds the base into a cursor and drops a retail instruction. */
    /* The character cursor starts at slot 1 and the flag cursor at its +0x33 status byte. */
    address = (u32)g_scenario_character_records;
    status_flags = (u8 *)(address + 0x67);
    character_bytes = (u8 *)(address + 0x34);
    for (; index < 99; index++) {
        bzero(character_bytes, 0x34);
        character_bytes += 0x34;
        /* Keep the flag publication after the clear call, as in the ROM. */
        *status_flags &= 0x7F;
        status_flags += 0x34;
    }

    /* D_801953F4 starts at the first soldier HP entry, indexed here from zero. */
    for (index = 119; index >= 0; index--) {
        D_801953F4[index] = 0;
    }

    index = 30;
    {
        u8 *rows25 = D_801974DE;
        for (; index < 50; index++) {
            bzero(rows25, 25);
            rows25 += 25;
        }
    }

    index = 0;
    last_record = g_legion_records;
    offset = 0;
    for (; index < 10; index++, offset += 11) {
        if (D_801969B9[offset] & 0x80) {
            bzero(last_record, 11);
        }
        last_record++;
    }
}

#define LEGIONS g_legion_records
#define SQUADS g_squad_records
#define CHARACTERS g_player_character_records

/*
 * Release the saved units and clear deployment. For enabled player legions,
 * use the first character's HP to decide which squads survive, then limit
 * followers to living soldiers in the anchor. Finally clear petrification
 * and fatigue on player records 0 through 98 and heal only survivors.
 */
void stage_cleanup_post_stage_player_army(void)
{
    int empty;
    int index;
    u8 *squads;
    u8 *commander;
    int row_offset;
    int offset_plus_one, offset_plus_two, offset_plus_three;
    u8 *squad_slot_zero;
    u8 *squad_slot_one;

    for (index = 0; index < D_801951A8; index++) {
        StageUnit *unit = (StageUnit *)&suspend_records_801910F0[index];
        func_0010746C(unit);
        if (unit->allocation) resource_free(unit->allocation);
        bzero(unit, sizeof(*unit));
    }

    index = 0;
    empty = 255;
    squad_slot_zero = D_801969BA;
    squad_slot_one = squad_slot_zero + 1;
    squads = squad_slot_zero;
    row_offset = 0;
    offset_plus_three = 3;
    offset_plus_two = 2;
    offset_plus_one = 1;
    /* This equivalent stride update keeps the independent row counters in retail order. */
    for (; index < 10;
         squads += 11, row_offset = sizeof(LegionRecord) - (u32)-row_offset, offset_plus_three += 11,
         offset_plus_two += 11, index++, offset_plus_one += 11) {
        int slot;
        if (!(((LegionRecord *)((u8 *)LEGIONS + row_offset))->flags & 1)) continue;
        /* Deployment is cleared before the side test, including on nonplayer rows. */
        ((LegionRecord *)((u8 *)LEGIONS + row_offset))->flags &= ~4;
        if (((LegionRecord *)((u8 *)LEGIONS + row_offset))->flags & 0x80) continue;
        slot = 0;
        {
            u8 *legion_base;
            u8 *squad_slot_two = D_801969BC;
            int legion_offset = row_offset;
            u8 *members = squads;
            u8 *next1 = (u8 *)((u32)offset_plus_one + (u32)squad_slot_one);
            u8 *next2 = (u8 *)((u32)offset_plus_one + (u32)squad_slot_two);
            u8 *next3 = (u8 *)((u32)offset_plus_one + (u32)D_801969BD);
            u8 *third = (u8 *)((u32)offset_plus_two + (u32)squad_slot_one);
            u8 *fourth = (u8 *)((u32)offset_plus_three + (u32)squad_slot_one);
            for (; slot < 5; slot++) {
                u8 member = members[slot];
                if (member != empty && !CHARACTERS[SQUADS[member].members[0]].record.hp) {
                    /* Losing the anchor clears its squad marker and the entire legion row. */
                    if (slot == 0) {
                        SQUADS[member].flags &= ~2;
                        legion_base = squad_slot_zero - 2;
                        bzero((u8 *)((u32)legion_offset + (u32)legion_base), sizeof(LegionRecord));
                        break;
                    }
                    /*
                     * Slot 1 pulls the whole suffix forward. Slots 2 and 3
                     * pull only the next entry. Recheck each changed slot.
                     */
                    switch (slot) {
                    case 1:
                        members[slot] = *next1;
                        *next1 = *next2;
                        *next2 = *next3;
                        *next3 = empty;
                        slot--;
                        break;
                    case 2:
                        members[slot] = *third;
                        *third = empty;
                        slot--;
                        break;
                    case 3:
                        members[slot] = *fourth;
                        *fourth = empty;
                        slot--;
                        break;
                    case 4:
                        members[slot] = empty;
                        slot--;
                        break;
                    }
                }
            }
        }
        /*
         * The second test checks only for 0xFF in slot zero. It does
         * not recheck the enable bit after the possible row clear.
         */
        if (((LegionRecord *)((u8 *)LEGIONS + row_offset))->squads[0] != empty) {
            u8 *cursor, *end, *followers_cursor, *member_end;
            int capacity = 0, followers;
            u16 *counts = g_player_soldier_hp_table;
            commander = SQUADS[((LegionRecord *)((u8 *)LEGIONS + row_offset))->squads[0]].members;
            member_end = commander + 5;
            /*
             * Count living soldier IDs in all five anchor slots. The
             * in-stage capacity trim instead reads IDs in slots 1 to 4.
             */
            do {
                int id = *commander++;
                if (id >= 100) capacity += counts[id] != 0;
            } while ((s32)commander < (s32)member_end);
            followers_cursor = squads + 1;
            followers = 0;
            end = squads + 5;
            do {
                followers += *followers_cursor++ != 255;
            } while ((s32)followers_cursor < (s32)end);
            /* Remove excess followers from slot 4 downward, skipping vacancies. */
            if (capacity < followers) {
                slot = 4;
                cursor = squads + 4;
                do {
                    if (*cursor != empty) {
                        *cursor = empty;
                        followers--;
                    }
                    slot--;
                    cursor--;
                } while (capacity < followers && slot >= 0);
            }
        }
    }
    for (index = 0; index < 50; index++) SQUADS[index].flags &= ~4;
    {
        u16 *hp;
        u8 *status;
        index = 0;
        hp = &CHARACTERS[0].record.hp;
        status = &CHARACTERS[0].record.status_flags;
        for (; index < 99; index++) {
            *status &= ~4;
            CHARACTERS[index].record.fatigue = 0;
            if (*hp) *hp = CHARACTERS[index].record.max_hp;
            /* A 56 byte player record advances the HP cursor by 28 halfwords. */
            hp += 28;
            status += 56;
        }
    }
}

/* === Undeployment and defeat === */

/*
 * Detach the unit at u if it belongs to a legion. Removing the anchor
 * clears the legion's enable and deployment bits and detaches the group.
 * For a follower, repair its side of the formation and refresh movement.
 */
void map_unit_detach_from_legion_on_undeploy(u32 *u) {
    u8 cls[5];
    s32 lg;
    s32 pos;
    s32 i;
    LegionRecord *l;
    if (!(*u & 0x40)) {
        return;
    }
    lg = func_0012E968(u);
    pos = map_unit_find_legion_slot(u);
    l = &g_legion_records[lg];
    if (*u & 0x80) {
        l->flags &= ~5;
        g_squad_records[((u8 *)u)[4]].flags &= ~2;
        for (i = 0; i < 5; i++) {
            if (((u8 *)l + i)[2] != 0xFF) {
                MapUnit *m = g_map_unit_ptrs[((u8 *)l + i)[2]];
                func_0010746C(m);
                m->flags &= ~0x80;
                m->flags &= ~0x40;
                m->flags &= ~0x4000;
                m->flags &= ~0x8000;
                m->flags &= ~0x10000;
            }
        }
    } else {
        u8 t;
        /* Only slot 3 can replace 1 and only slot 4 can replace 2. */
        switch (pos) {
            case 1:
                t = l->squads[3];
                l->squads[3] = 0xFF;
                l->squads[1] = t;
                break;
            case 2:
                t = l->squads[4];
                l->squads[4] = 0xFF;
                l->squads[2] = t;
                break;
            case 3:
                l->squads[3] = 0xFF;
                break;
            case 4:
                l->squads[4] = 0xFF;
                break;
        }
        func_0010746C(u);
        *u &= ~0x40;
        *u &= ~0x4000;
        *u &= ~0x8000;
        *u &= ~0x10000;
        for (i = 0; i < 5; i++) {
            if (((u8 *)l + i)[2] == 0xFF) {
                cls[i] = 0;
            } else {
                cls[i] = stage_squad_get_movement_type((u8 *)&g_squad_records[((u8 *)l + i)[2]]);
            }
        }
        l->move_type = (unsigned char)army_resolve_squad_movement_type((unsigned char)(cls[0]),(unsigned char)(cls[1]),(unsigned char)(cls[2]),(unsigned char)(cls[3]),(unsigned char)(cls[4]));
    }
    /*
     * Count via a fresh anchor lookup even on the disband path. That path
     * has already cleared the enable bit used by func_0012E968.
     */
    l->field_0A = 11 - map_unit_count_legion_squads(g_map_unit_ptrs[l->squads[0]]);
}

/* Clear a source's 0x34-byte characters and reset its runtime unit. */
void stage_clear_scenario_squad(s32 source_index)
{
    SquadRecord *source_record = &g_squad_records[source_index];
    MapUnit *unit = g_map_unit_ptrs[source_index];
    s32 slot;

    if (source_record->flags & 1) {
        for (slot = 0; slot < 5; slot++) {
            s32 member_index = source_record->members[slot];
            if (member_index != 0) {
                /* Soldiers have separate HP and status arrays indexed by ID. */
                if (member_index >= 100) {
                    D_8019532C[member_index] = 0;
                    D_80195480[member_index] = 0;
                } else {
                    bzero(&g_scenario_character_records[member_index], 52);
                }
            }
        }
        bzero(source_record, sizeof(*source_record));
    }
    /* Even a disabled source gets this flag reset. Clear active, wakeable and player. */
    source_record->flags = 0x80;
    func_0010746C(unit);
    unit->flags &= ~1;
    unit->flags &= ~0x10;
    unit->flags &= ~8;
}

/*
 * Clear the unit's camp flag and squad deployment, zero member HP and
 * remove soldier IDs. Reconcile player items, split or repair the legion
 * as needed and rebuild recovery exclusions. The caller manages wakeability.
 */
void map_unit_defeat_and_cleanup(RuntimeUnit *unit)
{
    u8 values[5];
    SquadRecord *source_record;
    s32 slot;
    /* The member cleanup and item comparison reuse a word in disjoint phases.
     * Separate locals rotate the pinned compiler's first-loop temporaries. */
    s32 value;

    if ((((MapUnit *)unit)->flags & MAP_UNIT_FLAG_CLASH_ALT) != 0)
        ((MapUnit *)unit)->flags &= ~MAP_UNIT_FLAG_CLASH_ALT;
    source_record = &g_squad_records[((MapUnit *)unit)->squad_index];
    source_record->flags &= ~4;
    for (slot = 0; slot < 5; ++slot) {
        value = source_record->members[slot];
        if (value == 0)
            continue;
        if (value >= 100) {
            source_record->members[slot] = 0;
            if (((MapUnit *)unit)->squad_index >= 30)
                D_8019532C[value] = 0;
            else
                g_player_soldier_hp_table[value] = 0;
        } else {
            if (((MapUnit *)unit)->squad_index >= 30) {
                g_scenario_character_records[value].hp = 0;
            } else {
                g_player_character_records[value].record.hp = 0;
            }
        }
    }
    if (((MapUnit *)unit)->squad_index < 30) {
        /*
         * Compute item capacity after removing soldiers. Only the resulting
         * prefix of the squad's item array is visited.
         */
        s32 count = (u16)stage_map_calc_squad_item_capacity(((MapUnit *)unit)->squad_index);
        for (slot = 0; slot < count; ++slot) {
            s32 item = source_record->items[slot];
            if (item != 0) {
                u8 *inventory, *end;
                s32 offset;
                /* Keep the copied byte value before the pointer setup, then
                 * the offset before the end: this preserves the retail schedule. */
                value = item;
                /*
                 * Search 40 four byte rows by ID at +0. Decrease +2
                 * only if positive. The squad slot clears even on a miss.
                 */
                inventory = &g_item_inventory[0].field02;
                offset = 0;
                end = inventory + 160;
                do {
                    if (((ScenarioInventory *)((u8 *)g_item_inventory + offset))->field00 == value) {
                        if (*inventory != 0)
                            --*inventory;
                        break;
                    }
                    inventory += 4;
                    offset += sizeof(ScenarioInventory);
                } while ((s32)inventory < (s32)end);
                source_record->items[slot] = 0;
            }
        }
    }
    if ((((MapUnit *)unit)->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) != 0) {
        s32 row_index = func_0012E968(unit);
        s32 selector = map_unit_find_legion_slot(unit);
        LegionRecord *row = &g_legion_records[row_index];
        /* The 0x40 membership test includes the anchor, which also has 0x80. */
        if ((((MapUnit *)unit)->flags & MAP_UNIT_FLAG_LEGION_ANCHOR) != 0) {
            row->flags &= ~5;
            g_squad_records[((MapUnit *)unit)->squad_index].flags &= ~2;
            for (slot = 0; slot < 5; ++slot) {
                s32 source = row->squads[slot];
                MapUnit *other;
                if (source == 0xFF)
                    continue;
                other = g_map_unit_ptrs[source];
                other->flags &= ~0x80U;
                other->flags &= ~0x40U;
                other->flags &= ~0x4000U;
                other->flags &= ~0x8000U;
                other->flags &= ~0x10000U;
                /*
                 * Request a wake for nonplayer followers. Player members
                 * cancel travel and keep their own position as destination.
                 */
                if ((other->flags & 8) == 0) {
                    if (slot != 0)
                        other->flags |= 0x20000000;
                } else {
                    func_0010746C(other);
                    other->flags |= 0x00800000;
                    other->dest_pos[0] = other->pos[0];
                    other->dest_pos[1] = other->pos[1];
                    other->dest_pos[2] = other->pos[2];
                    other->home_tile = other->map_cell;
                }
            }
        } else {
            /* Use the same paired replacements as undeployment, then recount the row. */
            switch (selector) {
            case 1:
                row->squads[1] = row->squads[3];
                row->squads[3] = 0xFF;
                break;
            case 2:
                row->squads[2] = row->squads[4];
                row->squads[4] = 0xFF;
                break;
            case 3:
                row->squads[3] = 0xFF;
                break;
            case 4:
                row->squads[4] = 0xFF;
                break;
            }
            ((MapUnit *)unit)->flags &= ~0x40U;
            ((MapUnit *)unit)->flags &= ~0x4000U;
            ((MapUnit *)unit)->flags &= ~0x8000U;
            ((MapUnit *)unit)->flags &= ~0x10000U;
            /* The classifier consumes five scratch bytes, not rewritten row IDs. */
            for (slot = 0; slot < 5; ++slot) {
                s32 source = row->squads[slot];
                if (source == 0xFF)
                    values[slot] = 0;
                else
                    values[slot] = stage_squad_get_movement_type((u8 *)&g_squad_records[source]);
            }
            row->move_type = army_resolve_squad_movement_type(values[0], values[1], values[2], values[3], values[4]);
            row->field_0A = 11 - map_unit_count_legion_squads(g_map_unit_ptrs[row->squads[0]]);
        }
    } else {
        /* Solo cleanup also clears the order bytes at +0x91 and +0x92. */
        ((MapUnit *)unit)->bytes_90[1] = 0;
        ((MapUnit *)unit)->bytes_90[2] = 0;
        ((MapUnit *)unit)->bytes_90[0] = 0;
        ((MapUnit *)unit)->byte_98 = 0;
        ((MapUnit *)unit)->float_9c = -1.0f;
    }
    stage_rebuild_character_recovery_exclusions();
}
