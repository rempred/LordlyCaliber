/*
 * Stage map services shared by command menus, clash resolution, movement
 * and mission events. DeploymentUnit and RuntimeUnit view different parts
 * of a MapUnit. SquadRecord stores five member IDs, LegionRecord stores
 * five squad indices and StageSiteRecord supplies ownership flags and rate.
 *
 * For stronghold changes, edit the score tiers in func_0012FBB8 and the
 * independent loss charge in stage_site_penalize_chaos_frame. The request
 * handlers change ownership. For legion changes, distinguish an explicit
 * departure from a capacity trim after the anchor loses soldiers.
 */

#include "common/syncprintf.h"
#include "common/types.h"
#include "game/army_records.h"
#include "game/character_record.h"
#include "game/map_unit.h"
#include "game/runtime_unit_source.h"
#include "game/stage_map_overlay_load.h"
#include "game/stage_map_site.h"
#include "game/stage_site.h"
#include "game/unit_cleanup.h"
#include "game/unit_record_lookup.h"

typedef struct DeploymentUnit {
    u32 flags;
    u8 source_index;
    u8 pad05[0x6F];
    s32 field74;
    u8 pad78[8];
    s32 field80;
    s32 field84;
    u8 pad88[9];
    u8 field91;
    u8 field92;
} DeploymentUnit;

typedef struct RuntimeUnit RuntimeUnit;

typedef float f32;

typedef struct {
    u16 item;
    u8 field02;
    u8 field03;
} EncodedItemEntry;

extern u8 D_801969BA[][11];
extern u8 D_801971F1[][25];
extern u8 D_801971F2[][25];
extern u16 D_80193BD8[][28];
extern u16 D_80195578[][26];
extern u8 D_80193BF3[][56];
extern u8 D_80195593[][52];
extern u8 D_801969BB[][11];
extern u8 D_801969BE[][11];
extern u8 D_801969C2[][11];
extern u8 g_chaos_frame;
extern u16 g_stage_clock_hour;
extern u8 D_80197AE6[];
extern u16 D_801951F0;
extern u8 D_8018F481;
extern s32 D_801F1070;
extern float *D_801F0D28;

static const double D_801EE8C0 __attribute__((aligned(4)));
static const char D_801EE8C8[32];

extern u8 D_801951B0[];
#include "game/stage_map_parameters.h"

extern EncodedItemEntry g_equipment_inventory[];
extern EncodedItemEntry g_item_inventory[];
extern u8 D_801939CC;
extern u16 D_801F1060[];
extern u8 D_801971FD[];
extern s32 D_801F0DE0;
extern s32 D_801F3610;
extern u8 D_801F365D;

extern u8 stage_legion_get_movement_type(u8 *row);
extern u32 func_00022e60(void);
extern int stage_squad_get_movement_type(u8 *);
extern void func_00147E28(s32 id);
extern s32 func_00131984(void);
extern void event_flag_set(s32, s32);
extern void func_00120BC0(RuntimeUnit *unit, f32 x, f32 y, f32 z, s32 has_destination);
extern s32 func_0005c110(s32);
extern s32 event_flag_test(s16);
extern void stage_site_open_panel(u16 site_index, s32 strip_index, s8 image_index, u8 image74_index);

/* === Legion departure and disbanding === */

/*
 * Return the first enabled legion containing this squad, or -1.
 * A player unit needs row bit 0x80 clear. Other units need it set.
 */
static inline s32 row_index_for_unit(DeploymentUnit *unit)
{
    u32 source_index = unit->source_index;
    s32 row_index;
    for (row_index = 0; row_index < 10; row_index++) {
        LegionRecord *row = &g_legion_records[row_index];
        u32 flags = row->flags;
        s32 slot;
        if (!(flags & 1)) {
            continue;
        }
        if (unit->flags & 8) {
            if (flags & 0x80) {
                continue;
            }
        } else if (!(flags & 0x80)) {
            continue;
        }
        for (slot = 0; slot < 5; slot++) {
            if (row->squads[slot] == source_index) {
                return row_index;
            }
        }
    }
    return -1;
}

/* Return the slot within the first matching row, or -1 if absent. */
static inline s32 slot_index_for_unit(DeploymentUnit *unit)
{
    u32 source_index = unit->source_index;
    s32 row_index;
    for (row_index = 0; row_index < 10; row_index++) {
        LegionRecord *row = &g_legion_records[row_index];
        u32 flags = row->flags;
        s32 slot;
        if (!(flags & 1)) {
            continue;
        }
        if (unit->flags & 8) {
            if (flags & 0x80) {
                continue;
            }
        } else if (!(flags & 0x80)) {
            continue;
        }
        for (slot = 0; slot < 5; slot++) {
            if (row->squads[slot] == source_index) {
                return slot;
            }
        }
    }
    return -1;
}

/*
 * Do nothing outside a legion. For an anchor, disable the row and release
 * every member. Otherwise release only unit and shift later squads forward.
 * The map request path uses pending bit 0x8000 for departure and can defer
 * the call to camera action 0x22. The unit must still resolve to a row.
 */
void map_unit_leave_or_disband_legion(DeploymentUnit *unit)
{
    /* The 0x40 membership bit is set on anchors too. Bit 0x80 distinguishes them. */
    if (unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) {
        s32 row_index = row_index_for_unit(unit);
        LegionRecord *row;
        s32 slot;
        slot_index_for_unit(unit);
        row = &g_legion_records[row_index];
        if (unit->flags & 0x80) {
            /*
             * Disable the legion and clear the squad anchor marker. The
             * five stored squad indices survive this branch.
             */
            row->flags &= ~1;
            D_801971F1[unit->source_index][0] &= ~2;
            for (slot = 0; slot < 5; slot++) {
                u32 source_index = row->squads[slot];
                if (source_index != 0xFF) {
                    MapUnit *member = g_map_unit_ptrs[source_index];
                    /*
                     * Cancel travel. Clear the order bytes at +0x92 and
                     * +0x91 and reset pursuit and tracked target indices.
                     */
                    func_0010746C(member);
                    member->bytes_90[2] = 0;
                    member->bytes_90[1] = 0;
                    member->words_7c[2] = -1;
                    member->words_7c[1] = -1;
                    /* Drop both legion bits, formation state and stored destination flag. */
                    member->flags &= ~0x80;
                    member->flags &= ~0x40;
                    member->flags &= ~0x4000;
                    member->flags &= ~0x8000;
                    member->flags &= ~0x10000;
                    member->flags &= ~0x800000;
                    /* Only nonplayer followers receive a wake request on disband. */
                    if (slot != 0 && !(member->flags & 8)) {
                        member->flags |= 0x20000000;
                    }
                }
            }
            /*
             * For a departing player, the solo movement path can turn
             * 0x02000000 into an HQ waypoint when movement type is not 7.
             */
            if (unit->flags & 8) {
                unit->flags |= 0x02000000;
            }
        } else {
            func_0010746C(unit);
            /* Retain the same reset-store order as the member path; KMC uses
               it to break a flags-load/mask scheduling tie. */
            unit->field92 = 0;
            unit->field91 = 0;
            unit->field84 = -1;
            unit->field80 = -1;
            unit->flags &= ~0x80;
            unit->flags &= ~0x40;
            unit->flags &= ~0x4000;
            unit->flags &= ~0x8000;
            unit->flags &= ~0x10000;
            unit->flags &= ~0x800000;
            if (unit->flags & 8) {
                unit->flags |= 0x02000000;
            }
            for (slot = 0; slot < 5; slot++) {
                if (row->squads[slot] == unit->source_index) {
                    s32 shift_slot;
                    /*
                     * Slide the full suffix left and put 0xFF at the end.
                     * Undeployment uses paired replacements instead.
                     */
                    for (shift_slot = slot; shift_slot < 5; shift_slot++) {
                        if (shift_slot == 4) {
                            row->squads[4] = 0xFF;
                        } else {
                            row->squads[shift_slot] = row->squads[shift_slot + 1];
                        }
                    }
                    break;
                }
            }
        }
        /* Refresh movement on the original row, even after clearing its enable bit. */
        row->move_type = stage_legion_get_movement_type((u8 *)row);
        {
            /*
             * Resolve the anchor again to compute 11 minus occupied slots.
             * After disband, func_0012E968 can return -1 because the old row
             * is disabled. There is no guard before indexing D_801969BA.
             */
            s32 new_row_index = func_0012E968(g_map_unit_ptrs[row->squads[0]]);
            s32 count = 0;
            const u8 *cursor = D_801969BA[new_row_index];
            const u8 *end = cursor + 5;
            do {
                count += *cursor++ != 0xFF;
            } while ((s32)cursor < (s32)end);
            row->field_0A = 11 - count;
        }
    }
}

/* === Command menu selection === */

/* Find the enabled legion for the menu unit's side and source index, or return -1. */
static inline s32 source_row_index(RuntimeUnitSource *unit)
{
    u32 source_index = unit->source_index;
    s32 row_index;
    for (row_index = 0; row_index < 10; row_index++) {
        LegionRecord *row = &g_legion_records[row_index];
        u32 flags = row->flags;
        s32 slot;
        if (!(flags & 1)) {
            continue;
        }
        if (unit->flags & 8) {
            if (flags & 0x80) {
                continue;
            }
        } else if (!(flags & 0x80)) {
            continue;
        }
        for (slot = 0; slot < 5; slot++) {
            if (row->squads[slot] == source_index) {
                return row_index;
            }
        }
    }
    return -1;
}

/* A first member within the character tables is present when its HP is nonzero. */
static inline s32 first_record_present(RuntimeUnitSource *unit)
{
    u32 source_index = unit->source_index;
    s32 member = D_801971F2[source_index][0];
    if ((member == 0) | (member >= 100)) {
        return 0;
    }
    if (source_index < 30) {
        return D_80193BD8[member][0] != 0;
    }
    return D_80195578[member][0] != 0;
}

/* Return 1 for a petrified first character, independently of HP. Other slots are ignored. */
static inline s32 first_record_flag4(RuntimeUnitSource *unit)
{
    u32 source_index = unit->source_index;
    s32 member = D_801971F2[source_index][0];
    s32 flags;
    if ((member == 0) | (member >= 100)) {
        return 0;
    }
    if (source_index < 30) {
        flags = D_80193BF3[member][0] & 4;
    } else {
        flags = D_80195593[member][0] & 4;
    }
    return flags != 0;
}

/*
 * Return the command table mode for unitView, in priority order.
 * Solo units use 9 for an unavailable first character, 2 for camp,
 * 5 for HQ and 1 otherwise. Legions use 4 for any camped squad,
 * 6 for any squad at HQ and 3 otherwise. First member ID 1 on the
 * queried squad suppresses either HQ variant.
 */
s32 map_unit_get_command_menu_mode(void *unitView)
{
    RuntimeUnitSource *unit = unitView;
    s32 result;
    if (unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) {
        LegionRecord *row = &g_legion_records[source_row_index(unit)];
        s32 slot;
        /* Camp bit 0x20000 on any occupied slot takes precedence over site checks. */
        for (slot = 0; slot < 5; slot++) {
            u32 source_index = row->squads[slot];
            if (source_index != 0xFF && (g_map_unit_ptrs[source_index]->flags & 0x00020000)) {
                break;
            }
        }
        if (slot < 5) {
            result = 4;
        } else {
            for (slot = 0; slot < 5; slot++) {
                u32 source_index = row->squads[slot];
                if (source_index != 0xFF) {
                    s32 field74 = g_map_unit_ptrs[source_index]->location;
                    /* The recorded location must name a site with the HQ bit 0x10. */
                    if (field74 != -1 && (g_stage_site_records[field74].flags & 0x10)) {
                        break;
                    }
                }
            }
            if (slot < 5) {
                /*
                 * The first ID comes from the queried unit even if a
                 * different squad was the one found at HQ.
                 */
                for (slot = 0; slot < 5; slot++) {
                    if (row->squads[slot] != 0xFF && D_801971F2[unit->source_index][0] == 1) {
                        break;
                    }
                }
                if (slot < 5) {
                    result = 3;
                } else {
                    result = 6;
                }
            } else {
                result = 3;
            }
        }
    } else {
        /* An empty first slot, soldier ID, zero HP or petrification selects mode 9. */
        if (!first_record_present(unit)) {
            result = 9;
        } else if (first_record_flag4(unit)) {
            result = 9;
        } else if (unit->flags & 0x00020000) {
            result = 2;
        } else {
            /* A value-producing expression keeps the retail shared return. */
            result = unit->field74 == -1 ? 1 :
                !(g_stage_site_records[unit->field74].flags & 0x10) ? 1 :
                D_801971F2[unit->source_index][0] == 1 ? 1 : 5;
        }
    }
    return result;
}

/* === Soldier capacity and pursuit === */

/* Count occupied legion slots, including the anchor, after resolving the unit's row. */
static inline s32 count_row_slots(MapUnit *unit)
{
    s32 row_index = func_0012E968(unit);
    /* Start the counter after the query, before forming the scan pointers. */
    s32 count = 0;
    u8 *slot = g_legion_records[row_index].squads;
    u8 *end = slot + 5;
    do {
        count += *slot != 0xFF;
        slot++;
    } while ((s32)slot < (s32)end);
    return count;
}

/*
 * Trim the anchor's legion to one follower per soldier ID in its last
 * four member slots. The clash cleanup removes dead soldiers before its
 * capacity check. This routine counts IDs without reading HP. A player
 * trim may arrive via pending bit 0x40000 and camera action 0x25.
 */
void map_unit_trim_legion_to_soldier_capacity(DeploymentUnit *unit)
{
    s32 row_index = row_index_for_unit(unit);
    s32 present = 0;
    s32 high_members = 0;
    /*
     * D_801969BB starts at squad slot 1 of each legion. Advance it in
     * parallel with member slots 1 through 4 of the supplied squad.
     */
    u8 *slot = D_801969BB[row_index];
    u8 *member_base = D_801971F2[unit->source_index];
    u8 *member = member_base + 1;
    u8 *end = member_base + 5;
    s32 remaining;

    do {
        u32 member_id;
        present += *slot != 0xFF;
        member_id = *member;
        high_members += member_id >= 100;
        member++;
        slot++;
    } while ((s32)member < (s32)end);

    /* Only the excess of occupied followers over soldier IDs must leave. */
    remaining = present - high_members;
    if (remaining > 0) {
        u32 sentinel = 0xFF;
        MapUnit **owners = g_map_unit_ptrs;
        /* Start at slot 4 and walk backward. Vacancies do not use up the excess. */
        u8 *cursor = D_801969BE[row_index];
        /* Keep this explicit back edge: a do/while lets KMC hoist four
           mask constants across the callback and grow the saved-register frame. */
clear_next_slot:
        {
            u32 source_index = *cursor;
            if (source_index != sentinel) {
                MapUnit *removed = owners[source_index];
                /*
                 * Clear travel, formation and destination flags. The
                 * removed nonplayer gets a wake request. Leave a hole
                 * here instead of shifting other slots.
                 */
                func_0010746C(removed);
                removed->flags &= ~0x80;
                removed->flags &= ~0x40;
                removed->flags &= ~0x4000;
                removed->flags &= ~0x8000;
                removed->flags &= ~0x10000;
                removed->flags &= ~0x800000;
                if (!(removed->flags & 8)) {
                    removed->flags |= 0x20000000;
                }
                *cursor = sentinel;
                remaining--;
            }
            cursor--;
        }
        if (remaining > 0) goto clear_next_slot;
    }
    /*
     * Refresh both cached values even when no slot was removed.
     * D_801969C2 addresses field_0A in each 11 byte legion row.
     */
    g_legion_records[row_index].move_type = stage_legion_get_movement_type((u8 *)&g_legion_records[row_index]);
    D_801969C2[row_index][0] =
        11 - count_row_slots(g_map_unit_ptrs[g_legion_records[row_index].squads[0]]);
}

/*
 * Return 1 only if index occurs before the -1 terminator in the unit's
 * target list at +0xA8 and still has all three required flags. A missing
 * list fails. This refresh check performs no distance or terrain search.
 */
s32 map_unit_is_valid_listed_target(RuntimeUnit *unit, s32 index)
{
    s32 *list = (s32 *)((MapUnit *)unit)->runtime_a0[2];
    /* Naming the -1 terminator before the search preserves its retail
     * lifetime with the pinned compiler. Keep the unit-table query after
     * the search so its address calculation stays on the matched path. */
    s32 sentinel = -1;

    if (list == 0) return 0;
    {
        s32 *cursor;

        for (cursor = list;; cursor++) {
            s32 value = *cursor;
            if (value == sentinel) return 0;
            if (value == index) break;
        }
        /* The mask requires active, wakeable and 0x20 on the target. */
        return (g_map_unit_ptrs[index]->flags & 0x31) == 0x31;
    }
}

/* === Stronghold alignment and Chaos Frame === */

/*
 * Score the player squad at site_index and apply one clamped Chaos Frame
 * change. Return 1 for a penalty tier, even when the stored value is already
 * zero. Rate 0xFF or a squad index of 30 or higher returns 0 before the roll.
 *
 * The site request handlers clear ownership bit 0x04 and set 0x02 for
 * both score outcomes. A penalty can force message selector 0x20 on the
 * direct path or 0x29 on the deferred path. The old 0x04 bit also affects
 * that selection. This routine itself leaves the site flags untouched.
 */
s32 func_0012FBB8(s32 squad_index, s32 site_index) {
    s32 average_value;
    s32 score;
    s32 penalty;
    s32 slots_end;
    s32 morale_value;
    s32 new_chaos_frame;
    s32 member_count;
    s32 random_value;
    s32 included_count;
    /* Keep the accumulated value narrow. KMC then computes the signed quotient
     * in a temporary and copies it back, preserving the retail division block. */
    u16 alignment;
    s32 alignment_gap;
    s32 work_value;
    s32 chaos_delta;
    s32 is_player_unit;
    u8 *slot;
    u8 member;
    u16 site_morale;
    u16 high_bit_adjustment;

    /*
     * Read StageSiteRecord.rate at +2 before testing the squad index.
     * The caller supplies a valid site and a nonnegative squad index.
     */
    site_morale = g_stage_site_records[site_index].rate;
    if ((site_morale & 0xFFFF) == 0xFF) {
        return 0;
    }
    if (squad_index >= SQUAD_RECORD_COUNT) {
        return 0;
    }

    /*
     * Use the low seven bits as the alignment target. Bit 0x80 adds
     * 40 to the score independently of the gap and random term.
     */
    high_bit_adjustment = (site_morale & 0x80) ? 0x28 : 0;
    site_morale &= 0x7F;
    alignment = 0;
    included_count = 0;
    /* Only the player table contributes to this average. */
    is_player_unit = 1;
    slot = g_squad_records[squad_index].members;
    slots_end = (s32)(slot + SQUAD_MEMBER_SLOT_COUNT);
    do {
        member = *slot;
        /*
         * Include IDs 1 through 98. ID 99, soldiers and empty slots are
         * excluded. No HP, petrification or leader check is made.
         */
        if ((member == 0) | (member >= 0x63U)) {
            goto next_member;
        }
        if (is_player_unit) {
            alignment += g_player_character_records[member].record.alignment;
        } else {
            alignment += g_scenario_character_records[member].alignment;
        }
        included_count++;
next_member:
        slot++;
        member_count = included_count & 0xFF;
    } while ((s32)slot < slots_end);
    /* Truncate the average, using alignment 50 if nobody qualified. */
    if (member_count == 0) {
        alignment = 0x32;
    } else {
        alignment = (s32)alignment / member_count;
    }

    /* The generator shifts an unsigned word right by two. The remainder is 0 to 7. */
    random_value = (s32)func_00022e60();
    work_value = random_value % 8;
    average_value = alignment & 0xFFFF;
    morale_value = site_morale & 0xFFFF;
    alignment_gap = average_value - morale_value;
    penalty = high_bit_adjustment & 0xFFFF;
    if (alignment_gap <= 0) {
        alignment_gap = morale_value - average_value;
    }
    /*
     * Score = absolute alignment gap + roll + high bit adjustment.
     * For example, a gap of 24 with the high bit clear reaches the first
     * penalty only on a roll of 7. A zero gap with the bit set scores 40 to 47.
     */
    score = alignment_gap + work_value + penalty;
    work_value = score & 0xFFFF;
    /*
     * Inclusive score ranges and Chaos Frame changes
     *    0 to  5    +2           51 to  80    -2
     *    6 to 15    +1           81 to 110    -3
     *   16 to 30     0          111 to 140    -4
     *   31 to 50    -1          141 and up    -5
     */
    if ((u32)work_value >= 0x8D) {
        chaos_delta = -5;
    } else if ((u32)work_value >= 0x6F) {
        chaos_delta = -4;
    } else if ((u32)work_value >= 0x51) {
        chaos_delta = -3;
    } else if ((u32)work_value >= 0x33) {
        chaos_delta = -2;
    } else if ((u32)work_value >= 0x1F) {
        chaos_delta = -1;
    } else if ((u32)work_value >= 0x10) {
        chaos_delta = 0;
    } else {
        chaos_delta = 2;
        if ((u32)work_value >= 6) {
            chaos_delta = 1;
        }
    }
    /*
     * Cap g_chaos_frame at 100. Below that cap the
     * shifted complement keeps nonnegative values and zeroes negatives.
     */
    new_chaos_frame = chaos_delta + g_chaos_frame;
    if (new_chaos_frame >= 0x65) {
        new_chaos_frame = 0x64;
    } else {
        new_chaos_frame &= (s32)~new_chaos_frame >> 31;
    }
    g_chaos_frame = new_chaos_frame;
    /* Keep this message predicate in sync with the first penalty tier at 31. */
    return (u32)(score & 0xFFFF) >= 0x1F;
}

/*
 * Apply the separate site loss charge for loc. The nonplayer request
 * path clears 0x02 and sets 0x04 before this call. Subtract 2 and clamp
 * to 0 through 100 unless the site has the unset rate 0xFF.
 */
void stage_site_penalize_chaos_frame(s32 loc) {
    s32 v;
    if (g_stage_site_records[loc].rate != 0xFF) {
        v = g_chaos_frame - 2;
        if (v > 100) {
            v = 100;
        } else if (v < 0) {
            v = 0;
        }
        g_chaos_frame = v;
    }
}

/* === Class forms and movement orders === */

/* Test for a living first character using the unit's squad index to select the roster. */
static __inline__ s32 value_present(MapUnit *unit)
{
    u32 source_index = unit->squad_index;
    s32 value = D_801971F2[source_index][0];
    s32 result = 0;
    if ((value == 0) | (value >= 100))
        return 0;
    if (source_index < 30)
        result = D_80193BD8[value][0] != 0;
    else
        result = D_80195578[value][0] != 0;
    return result;
}

/* Test petrification at character +0x33, which is 0x1B bytes past the HP field. */
static __inline__ s32 flag_present(MapUnit *unit)
{
    u32 source_index = unit->squad_index;
    /* Keep this query independent through the existing base-plus-two view. */
    s32 value = g_squad_records[source_index].members[0];
    s32 result = 0;
    if ((value == 0) | (value >= 100))
        return 0;
    {
        s32 flags;
        if (source_index < 30)
            flags = ((u8 *)D_80193BD8[value])[0x1B] & 4;
        else
            flags = ((u8 *)D_80195578[value])[0x1B] & 4;
        result = flags != 0;
    }
    return result;
}

/*
 * Switch matching secondary class IDs and refresh movement for their
 * squads and legions. Mode 1 selects day and 0 selects night. Mode 3
 * applies a mixed pair to player records only and skips deployed unit
 * actions. Other modes use the stage clock, with day from 6 through 17.
 * Keep those hours aligned with stage_map_update_time_of_day_lighting.
 */
void stage_update_day_night_class_forms(s32 mode)
{
    u8 old_values[2];
    u8 new_values[2];
    s32 entry, side, index, slot, group_index;
    u8 *character_bytes;
    SquadRecord *source, *cursor;
    LegionRecord *group;
    MapUnit *unit;
    /* Real scalar phases keep the first reset sentinel and later record
     * address in one saved register; a pointer-copy alias loses that allocation. */
    u32 word_work;

    /*
     * Day maps 0x60 to 0x5F and 0x2B to 0x2C. Night reverses both.
     * Mode 3 uses the day direction for the first pair and night for the second.
     */
    if (mode != 0) {
        if (mode == 1) {
            old_values[0] = 0x60;
            new_values[0] = 0x5F;
            old_values[1] = 0x2B;
            new_values[1] = 0x2C;
        } else if (mode == 3) {
            old_values[0] = 0x60;
            new_values[0] = 0x5F;
            old_values[1] = 0x2C;
            new_values[1] = 0x2B;
        } else if ((u32)(g_stage_clock_hour - 6) < 12) {
            old_values[0] = 0x60;
            new_values[0] = 0x5F;
            old_values[1] = 0x2B;
            new_values[1] = 0x2C;
        } else {
            old_values[0] = 0x5F;
            new_values[0] = 0x60;
            old_values[1] = 0x2C;
            new_values[1] = 0x2B;
        }
    } else {
        old_values[0] = 0x5F;
        new_values[0] = 0x60;
        old_values[1] = 0x2C;
        new_values[1] = 0x2B;
    }
    /* Update the class IDs in the 0x38-byte table and refresh their source units. */
    entry = 1;
    word_work = (u32)-1;
    for (; entry < 100; ++entry) {
        character_bytes = (u8 *)&g_player_character_records[entry];
        /*
         * Here side indexes the two class pairs. Require a primary class
         * at +0x11, then compare the secondary class at +0x12.
         */
        for (side = 0; side < 2; ++side) {
            if (!character_bytes[0x11])
                continue;
            if (character_bytes[0x12] != old_values[side])
                continue;
            character_bytes[0x12] = new_values[side];
            /* Only the first pair overwrites the player's primary class as well. */
            if (side == 0)
                character_bytes[0x11] = new_values[0];
            index = 0;
            cursor = g_squad_records;
            /*
             * Use the first matching squad and legion with any flags set.
             * These scans do not require their enable bits individually.
             */
            for (; index < 30; ++index, cursor++) {
                source = cursor;
                slot = 0;
                if (source->flags) {
                    for (; slot < 5; ++slot) {
                        if (source->members[slot] == entry)
                            break;
                    }
                    if (slot != 5)
                        break;
                }
            }
            if (index == 30)
                continue;
            unit = g_map_unit_ptrs[index];
            /* Always refresh the squad cache. Modes below 3 also update the live type. */
            source->field_18 = stage_squad_get_movement_type((u8 *)source);
            if (mode < 3)
                unit->unit_kind = source->field_18;
            group_index = 0;
            { LegionRecord *group_cursor = g_legion_records;
            for (; group_index < 10; ++group_index, group_cursor++) {
                group = group_cursor;
                slot = 0;
                if (group->flags) {
                    for (; slot < 5; ++slot) {
                        if (group->squads[slot] == index)
                            break;
                    }
                    if (slot != 5)
                        break;
                }
            }
            }
            if (group_index != 10)
                group->move_type = stage_legion_get_movement_type((u8 *)group);
            if (mode == 3)
                continue;
            if (!(source->flags & 4))
                continue;
            {
            s32 side_active = side != 0;
            u32 flags = unit->flags;
            /*
             * For the second pair in nonzero modes reaching here, cancel
             * orders and targeting on the solo unit or anchor. A changed
             * follower instead triggers a reset across its whole legion.
             */
            if (!(flags & 0x40)) {
                /* An explicit result preserves the bitwise test before inversion. */
                s32 active = (side_active != 0) & (mode != 0);
                if (active == 0)
                    goto secondary_mode;
                goto reset_primary;
            } else if ((side_active != 0) & (mode != 0)) {
                s32 member_index = 0;
                if (flags & 0x80) {
reset_primary:
                    func_0010746C(unit);
                    unit->word_24 = 0;
                    unit->bytes_90[2] = 0;
                    unit->bytes_90[1] = 0;
                    unit->words_7c[1] = word_work;
                    unit->words_7c[2] = word_work;
                    unit->flags &= ~0x2000U;
                    /* In mode 1 the changed unit receives request 0x80000. */
                    if (mode < 2)
                        unit->word_78 |= 0x80000;
                    if (unit->flags & 0x1000) {
                        unit->flags &= ~0x1000U;
                        unit->floats_ac[0] = 0.0f;
                        unit->floats_ac[1] = 0.0f;
                        unit->bytes_b4[0] = 0;
                    }
                } else {
                    u32 sentinel = 0xFF;
                    for (; member_index < 5; ++member_index) {
                        u32 source_index = group->squads[member_index];
                        if (source_index != sentinel) {
                            MapUnit *member = g_map_unit_ptrs[source_index];
                            func_0010746C(member);
                            member->word_24 = 0;
                            member->bytes_90[2] = 0;
                            member->bytes_90[1] = 0;
                            member->words_7c[1] = word_work;
                            member->words_7c[2] = word_work;
                            /*
                             * The group reset clears the remaining amount at
                             * +0xB0 but leaves the heading at +0xAC alone.
                             */
                            if (member->flags & 0x1000) {
                                member->flags &= ~0x1000U;
                                member->floats_ac[1] = 0.0f;
                                member->bytes_b4[0] = 0;
                            }
                        }
                    }
                    if (mode < 2)
                        unit->word_78 |= 0x80000;
                }
                goto after_primary;
            }
secondary_mode:
            /* Night queues the second pair's request on word_78 without that group reset. */
            if ((side_active != 0) & (mode == 0)) {
                unit->word_78 |= 0x02000000;
            }
after_primary:;
            }
            if (mode < 2) {
                if (unit->flags & 0x10) {
                    func_00147E28((s32)unit);
                    /*
                     * A solo unit with an unavailable first character can
                     * also receive 0x02000000 on flags, where the movement
                     * dispatcher reads it for an HQ return. This is a
                     * different word from the pending request above.
                     */
                    if ((!(unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER)) & (mode == 0)) {
                        if (!value_present(unit) || flag_present(unit)) {
                            func_0010746C(unit);
                            unit->bytes_90[2] = 0;
                            unit->bytes_90[1] = 0;
                            unit->words_7c[1] = word_work;
                            unit->words_7c[2] = word_work;
                            unit->flags &= ~0x800000U;
                            unit->flags &= ~0x2000U;
                            unit->flags |= 0x02000000;
                        }
                    }
                }
            }
        }
    }
    if (mode == 3)
        return;
    /* Apply the corresponding class updates to the 0x34-byte table. */
    for (entry = 1; entry < 100; ++entry) {
        word_work = (u32)&g_scenario_character_records[entry];
        for (side = 0; side < 2; ++side) {
            if (!((CharacterRecord *)word_work)->primary_class_id)
                continue;
            if (((CharacterRecord *)word_work)->secondary_class_id != old_values[side])
                continue;
            /*
             * Scenario records change primary class only if it matched the
             * old secondary. This rule applies to both pairs.
             */
            if (((CharacterRecord *)word_work)->primary_class_id == ((CharacterRecord *)word_work)->secondary_class_id)
                ((CharacterRecord *)word_work)->primary_class_id = new_values[side];
            ((CharacterRecord *)word_work)->secondary_class_id = new_values[side];
            index = 30;
            /* Indexed source form retains the observed base-plus-750 setup. */
            for (; index < 50; ++index) {
                source = &g_squad_records[index];
                slot = 0;
                if (source->flags) {
                    for (; slot < 5; ++slot) {
                        if (source->members[slot] == entry)
                            break;
                    }
                    if (slot != 5)
                        break;
                }
            }
            if (index == 50)
                continue;
            unit = g_map_unit_ptrs[index];
            /* The scenario pass updates the live movement type with the squad cache. */
            source->field_18 = stage_squad_get_movement_type((u8 *)source);
            unit->unit_kind = source->field_18;
            group_index = 0;
            { LegionRecord *group_cursor = g_legion_records;
            for (; group_index < 10; ++group_index, group_cursor++) {
                group = group_cursor;
                slot = 0;
                if (group->flags) {
                    for (; slot < 5; ++slot) {
                        if (group->squads[slot] == index)
                            break;
                    }
                    if (slot != 5)
                        break;
                }
            }
            }
            if (group_index != 10)
                group->move_type = stage_legion_get_movement_type((u8 *)group);
            if (!(source->flags & 4))
                continue;
            if (mode < 2) {
                if (unit->flags & 0x10)
                    func_00147E28((s32)unit);
            }
        }
    }
}

/* === Resetting solo orders === */

/* Check slot zero for a character with HP before resetting the ESET node. */
/* Numeric views preserve the observed 25/56/52-byte strides and the two
 * independent descriptor queries. They establish no array capacity. */
static inline s32 descriptor_value_present(RuntimeUnit *unit)
{
    u32 id = ((MapUnit *)unit)->squad_index;
    s32 value = D_801971F2[id][0];
    s32 result = 0;
    if ((value == 0) | (value >= 100))
        return 0;
    {
        if (id < 30)
            result = D_80193BD8[value][0] != 0;
        else
            result = D_80195578[value][0] != 0;
    }
    return result;
}

/* Return whether the first character has status bit 0x04 in the selected roster. */
static inline s32 descriptor_flag_present(RuntimeUnit *unit)
{
    u32 id = ((MapUnit *)unit)->squad_index;
    s32 value = D_801971F2[id][0];
    s32 result = 0;
    if ((value == 0) | (value >= 100))
        return 0;
    {
        s32 status_bit;
        if (id < 30)
            status_bit = ((u8 *)D_80193BD8[value])[0x1B] & 4;
        else
            status_bit = ((u8 *)D_80195578[value])[0x1B] & 4;
        result = status_bit != 0;
    }
    return result;
}

/* Return the flags with the requested mask removed. */
static inline u32 clear_flags(u32 flags, u32 mask)
{
    return flags & ~mask;
}

/*
 * Leave legion members and solo units with a living, unpetrified first
 * character unchanged and return 0. Otherwise cancel travel, clear targets,
 * set idle order 2 and ESET node 1, save the current XYZ and cell and return 1.
 */
s32 map_unit_reset_to_node_1_if_first_member_unavailable(RuntimeUnit *unit)
{
    s32 result = 0;
    if (((MapUnit *)unit)->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER)
        return 0;
    if (!descriptor_value_present(unit) || descriptor_flag_present(unit)) {
        u32 flags, publishedFlags;
        /* This volatile view retains the two observed flag-word reads. Separate
         * values preserve their allocation; this is a compiler workaround,
         * without evidence of original qualifiers or concurrent access. */
        volatile u32 *flagWord = (volatile u32 *)unit;
        f32 x, y, z;
        s32 index;
        func_0010746C(unit);
        result = 1;
        flags = *flagWord;
        x = ((MapUnit *)unit)->pos[0];
        y = ((MapUnit *)unit)->pos[1];
        z = ((MapUnit *)unit)->pos[2];
        index = ((MapUnit *)unit)->map_cell;
        *flagWord = (flags & ~0x2000U) | 0x800000;
        publishedFlags = ((MapUnit *)unit)->flags;
        ((MapUnit *)unit)->bytes_90[2] = 0;
        ((MapUnit *)unit)->bytes_90[1] = 0;
        ((MapUnit *)unit)->words_7c[2] = -1;
        ((MapUnit *)unit)->words_7c[1] = -1;
        ((MapUnit *)unit)->bytes_90[2] = 2;
        ((MapUnit *)unit)->eset_node_id = 1;
        ((MapUnit *)unit)->dest_pos[0] = x;
        ((MapUnit *)unit)->dest_pos[1] = y;
        ((MapUnit *)unit)->dest_pos[2] = z;
        ((MapUnit *)unit)->home_tile = index;
        /*
         * The position remains stored, but the final write removes
         * both 0x08000000 and the temporary destination bit 0x800000.
         */
        *flagWord = clear_flags(clear_flags(publishedFlags, 0x08000000), 0x800000);
    }
    return result;
}

/* === Starting units and sites === */

/* Whether the state byte is one of 0x3F to 0x42. */
s32 stage_is_id_3f_to_42(void)
{
    u8 state = D_8018F481;
    s32 result = (state == 0x3F || state == 0x41);

    if (state == 0x40 || state == 0x42) {
        result = 1;
    }
    return result;
}

/*
 * Place unit zero, or all occupied slots of its legion, at the first HQ
 * unless stage 0x3F selects another site. Stage 0x3F can add unit 1 and
 * stage 0x40 adds unit 7. These explicit site changes do not call the
 * alignment scorer or apply a Chaos Frame adjustment here.
 */
void stage_deploy_initial_player_units(void)
{
    /* Retail reserves a 16-byte stack slot for each coordinate buffer. */
    f32 position0[4];
    f32 position1[4];
    f32 position2[4];
    s32 special = 0;
    s32 selector;
    /* Reuse this counter across resets/search for the KMC register allocation. */
    s32 recordIndex;
    s32 i;
    LegionRecord *cursor;
    u8 *cursor0;
    u8 *cursor1;
    LegionRecord *record;
    MapUnit **units;
    MapUnit *unit;
    MapUnit *firstUnit;
    u8 stage0, stage1, stage2;
    s32 isStage0, isStage1, isStage2;

    /*
     * The legion reset depends on this predicate. The stage ID checks
     * below separately control placement.
     */
    if (func_00131984()) {
        u32 clearMask0;
        u32 clearMask1;
        recordIndex = 0;
        cursor0 = &g_legion_records[0].flags;
        do {
            if (!(*cursor0 & 0x80)) {
                *cursor0 &= 0xFE;
            }
            recordIndex++;
            cursor0 += sizeof(LegionRecord);
        } while (recordIndex < 10);
        /*
         * Clear all ten 11 byte rows, then clear the squad anchor marks
         * on enabled player squads and both legion bits on units 0 to 29.
         */
        bzero(g_legion_records, 0x6E);
        recordIndex = 0;
        cursor1 = &g_squad_records[0].flags;
        do {
            if ((*cursor1 & 1) && (*cursor1 & 2)) {
                *cursor1 &= 0xFD;
            }
            recordIndex++;
            cursor1 += sizeof(SquadRecord);
        } while (recordIndex < 30);
        recordIndex = 0;
        /* Explicit masks preserve their setup before the table address. */
        clearMask0 = ~0x40U;
        clearMask1 = ~0x80U;
        units = g_map_unit_ptrs;
        do {
            u32 flags;
            /* Share the later call argument's real pointer lifetime. */
            firstUnit = *units;
            flags = firstUnit->flags;
            flags &= clearMask0;
            flags &= clearMask1;
            firstUnit->flags = flags;
            recordIndex++;
            units++;
        } while (recordIndex < 30);
    }

    stage0 = D_8018F481;
    isStage0 = (stage0 == 0x3F) | (stage0 == 0x41);
    if ((stage0 == 0x40) | (stage0 == 0x42)) {
        isStage0 = 1;
    }
    if (isStage0) {
        if (stage0 == 0x3F) {
            /*
             * Values 2 and 3 select site 1. Values 4 through 8 select
             * site 3. Only 2 and 4 through 8 also place unit 1 at site 1.
             * Other values retain the HQ selector -1.
             */
            if (D_80197AE6[0] == 1) {
                selector = -1;
                event_flag_set(0xB0, 0);
            } else if (D_80197AE6[0] == 2) {
                selector = 1;
                special = 1;
                event_flag_set(0xB0, 1);
            } else if (D_80197AE6[0] == 3) {
                selector = 1;
                special = 0;
                event_flag_set(0xB0, 1);
            } else if (D_80197AE6[0] == 4) {
                selector = 3;
                special = 1;
                event_flag_set(0xB0, 1);
            } else if (D_80197AE6[0] == 5) {
                selector = 3;
                special = 1;
                event_flag_set(0xB0, 1);
            } else if (D_80197AE6[0] == 6) {
                selector = 3;
                special = 1;
                event_flag_set(0xB0, 1);
            } else if (D_80197AE6[0] == 7) {
                selector = 3;
                special = 1;
                event_flag_set(0xB0, 1);
            } else if (D_80197AE6[0] == 8) {
                selector = 3;
                special = 1;
                event_flag_set(0xB0, 1);
            } else {
                selector = -1;
                event_flag_set(0xB0, 0);
            }
            func_0012EA80(selector, position0);
            /* For an explicit site, replace ownership bit 0x04 with 0x02. */
            if (selector != -1) {
                g_stage_site_records[selector].flags = (g_stage_site_records[selector].flags & 0xFFFB) | 2;
            }
        } else {
            func_0012EA80(-1, position0);
          }
    } else {
        func_0012EA80(-1, position0);
    }

    /* Choose the first row with any flags set and squad zero in the anchor slot. */
    firstUnit = g_map_unit_ptrs[0];
    recordIndex = 0;
    cursor = g_legion_records;
    do {
        record = cursor;
        if (record->flags == 0) {
            recordIndex++;
        } else {
            if (record->squads[0] == 0) {
                break;
            }
            recordIndex++;
        }
        cursor = record + 1;
    } while (recordIndex < 10);

    if (recordIndex != 10) {
        for (i = 0; i < 5; i++) {
            /* Group base + index to retain the native ADDU operand order. */
            u8 index = ((u8 *)record + i)[2];
            MapUnit *selectedUnit;
            if (index == 0xFF) {
                continue;
            }
            selectedUnit = g_map_unit_ptrs[index];
            /* Only slot zero gets a nonzero final argument, as in solo placement. */
            func_00120BC0((RuntimeUnit *)selectedUnit,
                position0[0], position0[1], position0[2], i == 0);
        }
        record->flags |= 4;
    } else {
        func_00120BC0((RuntimeUnit *)firstUnit, position0[0], position0[1], position0[2], 1);
    }

    stage1 = D_8018F481;
    isStage1 = (stage1 == 0x3F) | (stage1 == 0x41);
    if ((stage1 == 0x40) | (stage1 == 0x42)) {
        isStage1 = 1;
    }
    if (isStage1) {
        if (special) {
            unit = g_map_unit_ptrs[1];
            func_0012EA80(1, position1);
            func_00120BC0((RuntimeUnit *)unit, position1[0], position1[1], position1[2], 1);
            /* D_801951F0 is the flags halfword for site 1. */
            D_801951F0 = (D_801951F0 & 0xFFFB) | 2;
        }
    }

    stage2 = D_8018F481;
    isStage2 = (stage2 == 0x3F) | (stage2 == 0x41);
    if ((stage2 == 0x40) | (stage2 == 0x42)) {
        isStage2 = 1;
    }
    if (isStage2) {
        if (stage2 == 0x40) {
            unit = g_map_unit_ptrs[7];
            func_0012EA80(1, position2);
            func_00120BC0((RuntimeUnit *)unit, position2[0], position2[1], position2[2], 1);
            D_801951F0 = (D_801951F0 & 0xFFFB) | 2;
        }
    }
}

/* === Boss site and victory credit === */

/*
 * On victory, func_001390F0 sets 0x02 on a found site before rewards.
 * stage_site_calc_bonus_soldiers counts each site with 0x02 using
 * P = 50 for rate 0xFF or the low seven bits otherwise. It truncates
 * base * (P / 100.0f) * 0.01 per site, replacing each zero with one.
 * The sum returns as a byte. Victory caps total soldiers at 200 and
 * skips adding them on stage 0x36.
 *
 * Return the site used for the timed defeat camera and victory credit.
 * Six stages use site zero, which follows unit 30. Stage 8 uses site 6.
 * Otherwise return the first position match or -1. The victory checks
 * in stage_map_events_and_outcomes.c run before this lookup for credit.
 */
s32 stage_site_find_boss_location(void)
{
    float point[3];
    float *unit;
    s32 i;
    u8 stage = D_8018F481;
    if (stage == 0x27 || (stage >= 0x2F && stage <= 0x30)
        || (stage >= 0x3C && stage <= 0x3D))
        return 0;
    if (stage == 0x33)
        return 0;
    if (stage == 8)
        return 6;
    /*
     * D_801F0D28 points to unit 30. Require both absolute X and Z
     * differences to be strictly below 0.01. This defines a square,
     * independent of the HQ radius and the unit's stored location.
     */
    unit = D_801F0D28;
    for (i = 0; i < D_801F1070; ++i) {
        float dx, dz;
        func_0012EA80(i, point);
        dx = unit[2] - point[0];
        if ((dx > 0.0f ? dx : -dx) < D_801EE8C0) {
            dz = unit[4] - point[2];
            if ((dz > 0.0f ? dz : -dz) < D_801EE8C0)
                break;
        }
    }
    if (i != D_801F1070)
        return i;
    return -1;
}

/* === Site ownership and inventory rewards === */

/*
 * Write the site's faction to out0 and its side code to out1.
 * Flag 0x02 takes priority and yields side 1. Flag 0x04 yields side 2.
 * With neither flag the output pair is (-1, 0).
 */
void stage_site_get_owner_faction(u16 site, s8 *out0, u8 *out1)
{
    u16 flags;

    /*
     * This view starts 28 bytes before StageSiteRecord.flags. Site rows
     * are 36 bytes apart. The two faction tables use a 12 byte stage stride.
     */
    flags = *(u16 *)(D_801951B0 + site * 36 + 28);
    if (flags & 2) {
        *out0 = D_801E7E10[D_8018F481].faction[0];
        /* When test 0x11 passes, flag 0x6B selects faction 1 if set or 4 if clear. */
        if (func_0005c110(0x11)) {
            if (event_flag_test(0x6B)) {
                *out0 = 1;
            } else {
                *out0 = 4;
            }
        }
        *out1 = 1;
    } else if (flags & 4) {
        *out0 = D_801E7E10[D_8018F481].faction[1];
        *out1 = 2;
    } else {
        *out0 = -1;
        *out1 = 0;
    }
}

/* === Encoded inventory rewards === */

/*
 * Add one entry for the low 15 bits of code. Bit 0x8000 selects equipment
 * (278 rows), otherwise search 40 item rows. Increment an existing total
 * at +3 up to 99 or fill the first zero ID. Report a full table through
 * func_80093540. The victory reward path passes mode zero.
 */
void func_00130E60(u16 code, u8 mode)
{
    u16 item = code & 0x7FFF;
    s32 index;

    /* Explicit read/add/write avoids the pinned compiler's duplicate byte-field
     * cursors and extra reload for postfix increment. Narrowing still wraps
     * at eight bits before the following clamps. */
    if (code & 0x8000) {
        for (index = 0; index < 0x116; index++) {
            if (g_equipment_inventory[index].item == item) {
                g_equipment_inventory[index].field03 = g_equipment_inventory[index].field03 + 1;
                if (g_equipment_inventory[index].field03 >= 100) {
                    g_equipment_inventory[index].field03 = 99;
                }
                break;
            }
        }
        if (index != 0x116) {
            return;
        }
        for (index = 0; index < 0x116; index++) {
            if (g_equipment_inventory[index].item == 0) {
                g_equipment_inventory[index].item = item;
                g_equipment_inventory[index].field03 = 1;
                break;
            }
        }
        if (index == 0x116) {
            func_00023940(D_801EE8C8, item);
        }
    } else {
        for (index = 0; index < 40; index++) {
            if (g_item_inventory[index].item == item) {
                g_item_inventory[index].field03 = g_item_inventory[index].field03 + 1;
                /* Only ordinary items in nonzero mode also increment byte +2. */
                if (mode) {
                    g_item_inventory[index].field02 = g_item_inventory[index].field02 + 1;
                }
                if (g_item_inventory[index].field03 >= 100) {
                    g_item_inventory[index].field03 = 99;
                }
                /* Clamp +2 to the updated total even when mode is zero. */
                if (g_item_inventory[index].field03 < g_item_inventory[index].field02) {
                    g_item_inventory[index].field02 = g_item_inventory[index].field03;
                }
                break;
            }
        }
        if (index != 40) {
            return;
        }
        for (index = 0; index < 40; index++) {
            if (g_item_inventory[index].item == 0) {
                g_item_inventory[index].item = item;
                g_item_inventory[index].field03 = 1;
                /* A new row in mode zero leaves +2 as found. */
                if (mode) {
                    g_item_inventory[index].field02 = 1;
                }
                break;
            }
        }
        if (index == 40) {
            func_00023940(D_801EE8C8, item);
        }
    }
}

/* === Site dispatch and path cleanup === */

/* Clear paths on all 50 unit pointers, including slots outside the active iteration bound. */
void stage_map_clear_all_unit_paths(void) {
    s32 i;
    for (i = 0; i < 50; i++) {
        func_001072B8(g_map_unit_ptrs[i]);
    }
}

/* Compute the same signed faction and side pair as stage_site_get_owner_faction. */
/* Keeping the output addresses in the inline helper retains the retail byte
 * stack slots and the signed load of out0 after the unit loop in KMC 2.7.2. */
static __inline__ void site_outputs(u16 site, s8 *out0, u8 *out1)
{
    u16 flags = *(u16 *)(D_801951B0 + site * 36 + 28);

    if (flags & 2) {
        *out0 = D_801E7E10[D_8018F481].faction[0];
        if (func_0005c110(0x11)) {
            if (event_flag_test(0x6B)) {
                *out0 = 1;
            } else {
                *out0 = 4;
            }
        }
        *out1 = 1;
    } else if (flags & 4) {
        *out0 = D_801E7E10[D_8018F481].faction[1];
        *out1 = 2;
    } else {
        *out0 = -1;
        *out1 = 0;
    }
}

/*
 * Select a variant for the low 16 bits of site and resolve the owner pair.
 * Clear all unit paths before passing those four arguments to the site
 * panel. Stage overrides below can replace the initial choice.
 */
void stage_site_dispatch_with_owner_faction(s32 site)
{
    s8 out0;
    u8 out1;
    s32 scenario;
    s32 scenario2;
    s32 site_id;
    s32 selection;
    s32 index;
    MapUnit **units;
    u16 flags;

    scenario = D_8018F481;
    site_id = (u16)site;
    /* Separate equal-result arms retain the individual retail comparisons;
     * joining the first or last pair with || folds them into range tests. */
    if ((scenario == 0x2D) && (site_id == 7)) {
        selection = 4;
    } else if ((scenario == 0x2E) && (site_id == 7)) {
        selection = 4;
    } else if (((scenario == 0x32) && (site_id == 6)) ||
               ((scenario == 0x14) && (site_id == 11)) ||
               ((scenario == 0x15) && (site_id == 11))) {
        selection = 5;
    } else if ((scenario == 0x25) && (site_id == 6)) {
        selection = 6;
    } else if ((scenario == 0x26) && (site_id == 6)) {
        selection = 6;
    } else {
        /*
         * The first matching bit wins. Test 0x800, 0x400, 0x20, 0x40
         * and 0x80 in that order. The fallback selector is 2.
         */
        flags = *(u16 *)(D_801951B0 + site_id * 36 + 28);
        if (flags & 0x800) {
            selection = 10;
        } else if (flags & 0x400) {
            selection = 9;
        } else if (flags & 0x20) {
            selection = 0;
        } else {
            /* A register halfword retains the fresh truncation/index sequence.
             * The flags view is the existing 36-byte record alias. */
            register u16 second_site = site;
            u16 flags2 = g_stage_site_records[second_site].flags;

            if (flags2 & 0x40) {
                selection = 1;
            } else {
                selection = (flags2 & 0x80) ? 3 : 2;
            }
        }
    }

    /*
     * These stages replace the prior selector unconditionally. Stage
     * 0x27 singles out sites 0 and 1, stage 0x33 sites 0 and 3, and
     * the two stage pairs sites 0 and 5.
     */
    scenario2 = D_8018F481;
    if ((u8)scenario2 == 0x27) {
        if ((u16)site == 0) {
            selection = 6;
        } else if ((u16)site == 1) {
            selection = 7;
        } else {
            selection = 8;
        }
    } else if ((u32)(scenario2 - 0x2F) < 2 ||
               (u32)(scenario2 - 0x3C) < 2) {
        if ((u16)site == 0) {
            selection = 4;
        } else if ((u16)site == 5) {
            selection = 8;
        } else {
            selection = 7;
        }
    } else if ((u8)scenario2 == 0x33) {
        if ((u16)site == 0) {
            selection = 5;
        } else if ((u16)site == 3) {
            selection = 8;
        } else {
            selection = 7;
        }
    }

    site_outputs((u16)site, &out0, &out1);

    index = 0;
    units = g_map_unit_ptrs;
    do {
        MapUnit *unit = *units++;

        index++;
        func_001072B8(unit);
    } while (index < 50);
    stage_site_open_panel(site, selection, out0, out1);
}

/* === Carried items and battle options === */

/* Pack the ten item bytes at squad offset +0x0D in place without changing their order. */
void stage_squad_compact_items(void *record)
{
    u8 buffer[10];
    u8 *write_cursor;
    u8 *read_cursor;
    s32 index;

    /* Preserve nonzero entries in order and zero the remaining field bytes. */
    bzero(buffer, 10);
    index = 0;
    write_cursor = buffer;
    do {
        u8 value = ((u8 *)record + index)[13];
        ++index;
        if (value != 0) {
            *write_cursor = value;
            ++write_cursor;
        }
    } while (index < 10);

    index = 0;
    read_cursor = buffer;
    do {
        u8 value = *read_cursor;
        ((u8 *)record + index)[13] = value;
        ++index;
        ++read_cursor;
    } while (index < 10);
}

/*
 * Tick six attack option timers. Set each matching availability bit if
 * the timer starts at zero or reaches zero, otherwise clear it. The stage
 * clock calls this on hour changes. Clash cleanup seeds disabled options
 * whose timers are zero with 0xA8 (168).
 */
void stage_tick_battle_attack_option_timers(void) {
    s32 i;
    for (i = 0; i < 6; i++) {
        if (D_801F1060[i] == 0 || --D_801F1060[i] == 0) {
            D_801939CC |= 1 << i;
        } else {
            D_801939CC &= ~(1 << i);
        }
    }
}

/*
 * Return 1 if any of the unit's ten item slots equals the low byte of
 * value_word. Zero can match an empty slot. Item 0x1A shifts the moving
 * unit's fatigue increment right once. Item 0x1B raises the rest subtraction
 * from 3 to 6. Item 0x1C can repeat a movement pass.
 */
/* Keep the callers' word interface; retail consumes only its low byte. */
s32 map_unit_squad_has_item(void *unit, s32 value_word)
{
    u8 value = (u8)value_word;
    u8 *cursor = D_801971FD + ((MapUnit *)unit)->squad_index * 25;
    u8 *end = cursor + 10;

    do {
        if (*cursor != value)
            ++cursor;
        else
            return 1;
    } while ((s32)cursor < (s32)end); /* Retail compares virtual addresses signed. */
    return 0;
}

/*
 * Return 1 if any character in the unit's squad has id among its four
 * equipped pieces or four class defaults. Reject ID zero and skip soldiers
 * and vacant slots. HP and petrification do not affect this lookup.
 */
s32 map_unit_squad_has_equipment(void *u, u16 id) {
    u8 sq;
    s32 player;
    u8 *m;
    u8 *end;
    if (id == 0) {
        return 0;
    found:
        return 1;
    }
    sq = ((MapUnit *)u)->squad_index;
    player = sq < 30;
    m = g_squad_records[sq].members;
    end = m + 5;
    do {
        s32 k = *m;
        CharacterRecord *c;
        CharacterClassRecord *cls;
        if (k >= 100 || k == 0) {
            goto next;
        }
        if (player) {
            c = &g_player_character_records[k].record;
        } else {
            c = &g_scenario_character_records[k];
        }
        if (c->equipment_slot_0 == id ||
            c->equipment_slot_1 == id ||
            c->equipment_slot_2 == id ||
            c->equipment_slot_3 == id) {
            goto found;
        }
        /*
         * Any nonzero related_class_id on the primary class selects
         * secondary defaults. The related ID itself is not the index.
         */
        if (g_class_records[c->primary_class_id].related_class_id != 0) {
            cls = &g_class_records[c->secondary_class_id];
        } else {
            cls = &g_class_records[c->primary_class_id];
        }
        if (cls->default_equipment_slot_0 == id ||
            cls->default_equipment_slot_1 == id ||
            cls->default_equipment_slot_2 == id ||
            cls->default_equipment_slot_3 == id) {
            goto found;
        }
    next:
        m++;
    } while ((s32)m < (s32)end);
    return 0;
}

/* Return 1 only when both state words are zero and D_801F365D bit 0x02 is clear. */
s32 func_00131624(void) {
    s32 r = D_801F0DE0 == 0;
    if (D_801F3610 != 0) {
        r = 0;
    }
    if (D_801F365D & 2) {
        r = 0;
    }
    return r;
}

/* Define these after the functions so KMC loads the named doubles. */
static const u32 s_padding_801EE894 = 0;

/* Preserve the four byte lead-in before the aligned doubles in the overlay. */
const double D_801EE898 __attribute__((aligned(4))) = 3.141592653589793;
const double D_801EE8A0 __attribute__((aligned(4))) = 3.141592653589793;
const double D_801EE8A8 __attribute__((aligned(4))) = 3.141592653589793;
const double D_801EE8B0 __attribute__((aligned(4))) = 3.141592653589793;
const double D_801EE8B8 __attribute__((aligned(4))) = 0.5;
static const double D_801EE8C0 __attribute__((aligned(4))) = 0.01;
static const char D_801EE8C8[32] = "no space to put item[%d]\n";
