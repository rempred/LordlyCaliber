/*
 * Stage map callbacks for deployment, formation, list focus and scripted events.
 * D_801F0DE0 selects the map state, D_801F0DE8 its substate and D_801F3658 the selected
 * unit. Bit 0 of D_801F365D is set on modal paths. The arguments at D_801F0E00 and
 * D_801F0E04 change meaning with the state.
 *
 * When tuning deployment, keep the count shown by dialog 0x19 in sync with
 * stage_map_count_free_deployment_slots. For the tile 0x17 event, the shift per update
 * and the final terrain cost writes control different parts of the transition.
 */
#include "common/types.h"
#include "game/stage_map_camera_pointer.h"
#include "game/dialogue_inserts.h"
#include "game/stage_map_region_timer.h"
#include "game/runtime_unit_source.h"
#include "game/stage_map_camera.h"
#include "game/stage_map_dialog_calls.h"
#include "game/stage_map_site.h"
#include "game/unit_record_lookup.h"

/* Each step advances one movement row of 32 halfword costs at a fixed tile column. */
typedef struct {
    u16 field_00;
    u8 pad[0x3E];
} Slot11B;

extern s32 D_801F0E04;
extern s32 D_801F0DE0;
extern s32 D_801F0DE8;
extern s32 D_801F3658;
extern u8 D_801F365D;
extern u8 D_801F0FE0;
extern volatile s32 D_801F0E00;
extern s8 D_801F3680;
extern s16 D_801F36D0;
extern u8 D_80213780;
extern u8 D_80213781;
extern u8 D_80213782;
extern void *D_801F39A8;
extern u8 D_801F3674;
extern s8 D_801F0B20[];
extern u8 D_801969C0[];
extern u8 D_80214EB8;
extern u8 D_801F0FDF;
extern u8 D_801F0FE1;
extern u8 D_80214EB9;
extern u8 D_801969BA[];
extern struct {
    f32 x0;
    f32 z0;
    f32 x1;
    f32 z1;
} D_801F0D98;
extern struct {
    u8 pad[0x33];
    u8 b33;
} g_scenario_resource_containers;
extern s32 D_801EACC8;
extern Slot11B D_801F3706[];
extern u8 D_801F0E07;
extern s32 D_801EACCC;

u32 *D_801F0D54;

extern u8 D_8018F481;
extern u16 g_stage_clock_hour;

extern void func_0015DF10(u32 value);
extern void *resource_free(void *ptr);
extern s32 stage_map_count_free_deployment_slots(void);
extern void stage_map_format_two_digit_count(s32, s8 *);
extern void stage_map_commit_selected_unit_route(s32 k);
extern void stage_map_clear_selected_unit_route(s32 k);
extern s32 map_unit_index_below_limit_or_minus_one(s32);
extern void func_001072B8(void *object);
struct RuntimeUnit;
extern void map_unit_step_displacement(struct RuntimeUnit *runtime);
extern s32 func_0005c110(s32);
extern void func_0005c090(s32, s32);
extern void stage_map_clear_all_unit_paths(void);

const char D_801EE460[24] = "There is NO-TEXT.\n";

/* === Deployment and legion formation === */
/*
 * Consume a ready deployment list result in state 0x0C. Free the list even on cancel
 * (0xFF), which returns to the main menu. Only type 0 supplies a squad for the action 2
 * confirmation dialog.
 */
void stage_map_handle_deployment_selection(void)
{
    u8 *request = &D_80213780;
    MapUnit *unit;
    if (request[0] == 0) {
        return;
    }
    resource_free(D_801F39A8);
    D_801F39A8 = 0;
    if (D_80213781 != 0) {
        if (D_80213781 == 0xFF) {
            D_801F3658 = -1;
            D_801F0DE0 = 3;
            D_801F0DE8 = 0;
            D_801F0FE0 = 0;
            D_801F365D |= 1;
        }
        return;
    }
    unit = g_map_unit_ptrs[D_80213782];
    /*
     * The legion needs one place per occupied slot, including its lead. Solo selections
     * skip this extra capacity check.
     */
    if (unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) {
        s32 available = stage_map_count_free_deployment_slots();
        s32 required = map_unit_count_legion_squads(unit);
        /*
         * Free places are ten less the count of active squads below 30 with both 0x30
         * bits, floored at zero. Equality admits the legion.
         */
        if (available < required) {
            s8 *text;
            D_801F0DE0 = 9;
            D_801F3680 = -1;
            D_801F36D0 = 0x19;
            func_0015DF10(9);
            text = D_801F0B20;
            D_801F3674 = 1;
            /*
             * Three strings eight bytes apart show required, already used and remaining
             * places.
             */
            stage_map_format_two_digit_count(required, text);
            D_8018F500 = text;
            stage_map_format_two_digit_count(10 - available, text + 8);
            D_8018F504 = (u8 *)(text + 8);
            stage_map_format_two_digit_count(available, text + 0x10);
            D_8018F508 = (u8 *)(text + 0x10);
            return;
        }
        if (unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) {
            D_801F0E04 = func_0012E968(unit);
        }
    }
    D_801F0DE0 = 9;
    D_801F0E00 = request[2];
    D_8018F500 = map_unit_get_squad_leader_or_first_member(unit);
    {
        u32 flags = *(u32 *)unit;
        /*
         * Action 2 handles the reply. Dialog 0x7C asks for a legion and 0x1D for a
         * single squad.
         */
        D_801F3680 = 2;
        if (flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) {
            D_801F36D0 = 0x7C;
        } else {
            D_801F36D0 = 0x1D;
        }
    }
    D_801F3674 = 2;
}

/*
 * Store the formation for the row already in D_801F0E04. Refresh the selected unit's
 * command mode and reopen page 3 at cursor zero.
 */
void stage_map_set_legion_formation_and_reopen_menu(void)
{
    MapUnit **selected_unit;
    /*
     * D_801969C0 addresses formation at +8 in each 11 byte LegionRecord. Choices start
     * at zero and stored formations start at one.
     */
    D_801969C0[D_801F0E04 * 11] = D_80214EB8 + 1;
    D_801F0DE0 = 4;
    selected_unit = &g_map_unit_ptrs[D_801F3658];
    D_801F0FE1 = map_unit_get_command_menu_mode(*selected_unit);
    D_801F0FDF = 3;
    D_801F0FE0 = 0;
}

/*
 * Finish the route editor's formation choice. Cancel restores the unit in state 1.
 * Other high bit results wait. A completed choice uses D_80214EB8 for the formation and
 * D_80214EB9 only for result status.
 */
void stage_map_handle_route_formation_selection(void)
{
    u8 selection = D_80214EB9;
    if (selection == 0xFF) {
        D_801F0DE0 = 1;
        D_801F3658 = D_801F0E00;
        D_801F365D &= 0xFE;
    } else if (!(selection & 0x80)) {
        MapUnit *unit = g_map_unit_ptrs[D_801F0E00];
        s32 *current_legion;
        s32 legion_index;
        D_801969C0[func_0012E968(unit) * 11] = D_80214EB8 + 1;
        legion_index = func_0012E968(unit);
        current_legion = &D_801F0E04;
        /*
         * Test the old argument before replacing it with the row. Nonzero clears the
         * route. Zero commits it and discards pending arrival bit 1.
         */
        if (*current_legion != 0) {
            *current_legion = legion_index;
            stage_map_clear_selected_unit_route(0);
        } else {
            *current_legion = legion_index;
            stage_map_commit_selected_unit_route(0);
            unit->word_78 &= ~1;
        }
    }
}

/* === Map list and event movement === */
/*
 * Handle a ready list result. Focus a site with camera action 0x16 or a unit with 0x17.
 * A legion selects its lead. Unhandled types release the modal bit.
 */
void stage_map_focus_on_list_selection(void)
{
    float point[3];
    volatile MapUnit *unit;
    s32 index;

    if (D_80213780) {
        D_801F0DE0 = 0;
        D_801F0DE8 = 0;
        switch (D_80213781) {
        case 0:
            index = D_80213782;
            goto select_unit;
        case 1:
            func_0012EA80(D_80213782, point);
            D_801F0E00 = D_80213782;
            stage_map_begin_camera_action(point[0], point[1], point[2], D_8018F58C, 0x16);
            break;
        case 2:
            /*
             * Mask off the high bit and read squads[0] at +2 of the selected legion
             * row.
             */
            index = D_801969BA[(D_80213782 & 0x7F) * 11];
        select_unit:
            /*
             * The list must supply a valid slot. An index of 50 or more becomes -1 and
             * is used immediately below.
             */
            index = map_unit_index_below_limit_or_minus_one(index);
            D_801F0E00 = index;
            unit = g_map_unit_ptrs[index];
            D_801F3658 = index;
            stage_map_begin_camera_action(unit->pos[0], unit->pos[1], unit->pos[2], D_8018F58C, 0x17);
            break;
        default:
            D_801F365D &= ~1;
        }
    }
}

/*
 * Shift active, wakeable units off coarse tile 0x17, except movement type 1. On a
 * countdown check with no movement, block this tile for every movement row and start
 * the HQ event dialog.
 */
void stage_map_shift_units_on_tile_0x17(void)
{
    s32 moved = 0;
    s32 i;
    u8 *map = (u8 *)((s32 *)&g_scenario_resource_containers)[g_scenario_resource_containers.b33];
    for (i = 0; i < 50; i++) {
        MapUnit *unit = g_map_unit_ptrs[i];
        u32 flags;
        s32 cell;
        /* All 50 slots receive this call before any movement filter. */
        func_001072B8(unit);
        if ((unit->flags & 0x11) != 0x11) {
            continue;
        }
        if (unit->unit_kind == 1) {
            continue;
        }
        if (map[unit->map_cell] != 0x17) {
            continue;
        }
        /*
         * Move 5/32 world units per call along negative Z on 0x0D or negative X
         * otherwise.
         */
        if (D_8018F481 == 0xD) {
            unit->pos[2] -= 0.15625f;
        } else {
            unit->pos[0] -= 0.15625f;
        }
        moved = 1;
        /* Truncate each map coordinate separately, then flatten as 64 * row + column. */
        cell = ((s32)((unit->pos[2] - D_801F0D98.z0) * 64.0f / (D_801F0D98.z1 - D_801F0D98.z0)) << 6) +
               (s32)((unit->pos[0] - D_801F0D98.x0) * 64.0f / (D_801F0D98.x1 - D_801F0D98.x0));
        flags = unit->flags;
        unit->flags = flags & ~MAP_UNIT_FLAG_HAS_DEST;
        unit->map_cell = cell;
        /*
         * Always clear the stored destination bit. Only unrouted units rebase the
         * destination coordinates and home cell here.
         */
        if (!(flags & 2)) {
            unit->dest_pos[0] = unit->pos[0];
            unit->dest_pos[1] = unit->pos[1];
            unit->dest_pos[2] = unit->pos[2];
            unit->home_tile = unit->map_cell;
        }
    }
    if (--D_801EACC8 == 0) {
        /*
         * Restoring one retries the check on every subsequent call while units still
         * move.
         */
        D_801EACC8++;
        if (!moved) {
            D_801EACC8 = 60;
            D_801F0DE0 = 0;
            D_801F365D &= 0xFE;
            /*
             * D_801F3706 is 0x2E bytes past D_801F36D8, the halfword at column 0x17.
             * Each row receives the impassable cost 0xFFFF.
             */
            for (i = 0; i < 8; i++) {
                D_801F3706[i].field_00 = 0xFFFF;
            }
            D_801F0DE0 = 0x31;
            D_801F365D |= 1;
        }
    }
}

/* === Text completion and battle return === */
/*
 * Wait for bit 0 on text channel zero. Actions 5 and 14 repeat the effects of their
 * command dialog counterparts before the common selection and dialog reset.
 */
void stage_map_finish_text_dialog(void)
{
    if (func_000ec9ec(0) & 1) {
        switch (D_801F3680) {
        case 5:
            func_0015DF10(0x17C);
            /* Clear the unit bit required by the player request scan. */
            g_map_unit_ptrs[D_801F3658]->flags &= ~0x20;
            break;
        case 14: {
            MapUnit *unit = g_map_unit_ptrs[D_801F0E00];
            /*
             * The low nibble selects the timed slot. If free, a nonzero high nibble
             * starts 600 ticks instead of 300. The resets below run even if the slot
             * was busy.
             */
            func_0013A3D8(unit, D_801F0E07);
            func_001072B8(unit);
            unit->bytes_90[0] = 0;
            unit->bytes_90[2] = 0;
            unit->bytes_90[1] = 0;
            /*
             * Clear acquired pursuit (+0x84) and explicit unit target (+0x80) together.
             */
            unit->words_7c[2] = -1;
            unit->words_7c[1] = -1;
            unit->flags &= ~MAP_UNIT_FLAG_HAS_DEST;
            break;
        }
        }
        D_801F3658 = -1;
        D_801F3680 = -1;
        D_801F0DE0 = 0;
        D_801F0DE8 = 0;
        D_801F36D0 = -1;
        D_801F365D &= 0xFE;
    }
}

/*
 * Advance each unit carrying displacement bit 0x1000 in state 0x30. Return to idle when
 * no processed unit still has that bit after its step.
 */
void stage_map_update_unit_pushback(void)
{
    s32 i;
    s32 any_pending;
    i = 0;
    any_pending = 0;
    for (; i < g_map_unit_active_count; i++) {
        MapUnit *unit = g_map_unit_ptrs[i];
        if (unit->flags & MAP_UNIT_FLAG_NO_DORMANT) {
            map_unit_step_displacement((struct RuntimeUnit *)unit);
            /*
             * Even the last step sets MOVING. The second test observes the updated
             * displacement bit.
             */
            unit->flags |= MAP_UNIT_FLAG_MOVING;
            if (unit->flags & MAP_UNIT_FLAG_NO_DORMANT) {
                any_pending = 1;
            }
        }
    }
    if (!any_pending) {
        D_801F0DE0 = 0;
        D_801F0DE8 = 0;
        D_801F365D &= 0xFE;
    }
}

/* === HQ camera and message sequence === */
/*
 * Use D_801EACCC to separate HQ focus, opening the message and polling for completion.
 * Stage 13 can skip focus and text entirely when both the flag and word tests are
 * clear.
 */
void stage_map_update_hq_event_dialog(void)
{
    float point[3];
    s32 message = 0;
    if (D_801EACCC == 0) {
        if (D_8018F481 == 13 && !func_0005c110(14) && !(*D_801F0D54 & 0x10)) {
            D_801F0DE0 = 0;
            D_801EACCC = 0;
            D_801F365D &= ~1;
            return;
        }
        /* Site -1 resolves to the first site with the HQ flag 0x10. */
        func_0012EA80(-1, point);
        stage_map_begin_camera_action(point[0], point[1], point[2], D_8018F58C, 0x33);
        ++D_801EACCC;
    } else if (D_801EACCC == 1) {
        if (D_8018F481 == 13 && !func_0005c110(14)) {
            message = 0x26B;
        } else if (D_8018F481 == 13 && func_0005c110(14)) {
            message = 0x26C;
        } else {
            s32 stage = D_8018F481;
            s32 offset;
            if ((u8)stage == 17) {
                message = 0x26D;
            } else {
                /*
                 * Each stage group selects a block of three consecutive hour messages.
                 */
                if ((u8)stage == 0x27)
                    offset = 0;
                else if ((u32)(stage - 0x2F) < 2 || (u32)(stage - 0x3C) < 2)
                    offset = 3;
                else
                    offset = 6;
                /*
                 * Only hours 13, 16 and 18 select an ID and clear flag 0x25 here. Other
                 * hours leave message at zero.
                 */
                switch (g_stage_clock_hour) {
                case 13:
                    message = offset + 0x26E;
                    func_0005c090(0x25, 0);
                    break;
                case 16:
                    message = offset + 0x26F;
                    func_0005c090(0x25, 0);
                    break;
                case 18:
                    message = offset + 0x270;
                    func_0005c090(0x25, 0);
                    break;
                }
            }
        }
        /*
         * Release unit paths before opening channel zero. The last phase waits for
         * completion bit 0.
         */
        stage_map_clear_all_unit_paths();
        func_000ec838(0, (u16)message, 160, 120, 160, 50, 125, 0, 0);
        ++D_801EACCC;
    } else if (func_000ec9ec(0) & 1) {
        D_801F0DE0 = 0;
        D_801EACCC = 0;
        D_801F365D &= ~1;
    }
}
