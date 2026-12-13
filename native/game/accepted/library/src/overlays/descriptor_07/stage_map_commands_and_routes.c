/*
 * Stage map input, command menus and order editing. D_801F0DE0 selects the handler,
 * D_801F0DE8 its substate. D_801F3658 indexes the selected MapUnit. In D_801F365D, mask
 * 1 marks modal work and mask 2 pauses the ordinary unit loop. Input numbers below
 * index the masks in D_801F0CA0.
 *
 * For command availability, start with map_unit_get_command_menu_mode, then follow the
 * table filters and the MenuEntry callback. For travel rules, check both the cursor and
 * list paths. They share waypoint storage but apply different checks before appending a
 * point.
 *
 * The editor keeps three cell indices starting at D_801F36C4. Each point also needs an
 * XYZ triple at unit +0x28, a committed cell at +0x58 and a tag byte at +0xBD. Changing
 * the point limit requires updating all four layouts and the consumers of field_20.
 */
#include "common/bcopy.h"
#include "common/syncprintf.h"
#include "common/types.h"
#include "game/army_records.h"
#include "game/dialog134.h"
#include "game/map_unit.h"
#include "game/runtime_unit_source.h"
#include "game/stage_map_camera.h"
#include "game/stage_map_command_data.h"
#include "game/stage_map_commands.h"
#include "game/stage_map_dialog_calls.h"
#include "game/stage_map_draw.h"
#include "game/stage_map_request.h"
#include "game/stage_map_requests.h"
#include "game/stage_map_selection.h"
#include "game/stage_map_site.h"
#include "game/unit_cleanup.h"
#include "game/unit_record_lookup.h"

typedef struct {
    u16 map_id;
    u8 pad02[6];
    float field_08, field_0C;
    u8 pad10[4];
    float speed;
} MapZoom;

typedef float f32;

typedef struct Q7Unit Q7Unit;

typedef struct { f32 value; } CoordinateWord;

typedef void (*MenuAction)(void);

/*
 * A 0x24 byte menu row includes the action at +0x18. The menu rebuild assigns displayed
 * indices after filtering.
 */
typedef struct {
    s32 index, kind, field08, field0C, field10, field14;
    MenuAction select;
    s32 field1C, field20;
} MenuEntry;

typedef struct {
    u8 bytes[10];
    u8 unit_number;
} UnitLink;

typedef struct RuntimeUnit RuntimeUnit;

typedef struct {
    float min_x, min_z, max_x, max_z;
} MapBounds;

typedef struct { s32 slot; } MapSelection;

typedef struct { u32 words[0x2580 / 4]; } UnitBank;

typedef struct { u32 words[0x2e0 / 4]; } MapState;

typedef struct { u32 words[0x58 / 4]; } CameraState;

typedef struct { void *allocation; u8 pad04[0x20]; } MapRecord;

/* The dialog reads the four bytes at +0x90 as one word. */
typedef struct {
    u8 pad00[0x90];
    u32 state_bits;
} UnitDialogFields;

typedef struct {
    s32 value;
} DialogStateWord;

typedef struct {
    s8 value;
} MenuChoice;

typedef struct {
    u8 pad00[0x28];
    struct { f32 x, y, z; } points[3];
} UnitWaypoints;

#define UNIT_WAYPOINTS(u) (((UnitWaypoints *)(u))->points)

/*
 * Two signed result slots let the editor wait for a route reply or a separate list
 * choice.
 */
typedef struct { signed short primary : 8, secondary : 8; } States;

extern MapZoom *D_801AB850;
extern u8 D_801F365D;
extern u8 D_801F105F[];
extern u8 D_801F105A;
extern u8 D_800E9C13;
extern u8 D_800E7AB9;
extern u16 *D_800C4BDC;
extern u16 *D_801F0CA0;
extern s32 D_801F3610;
extern s32 D_801F0DFC;
extern s32 D_801F0DF8[];
extern s32 D_801F0DF0;
extern s32 D_801F0BA8[];
extern s32 D_801F3658;
extern s32 D_801F3A30;
extern s32 *D_801F0BB0[];
extern float D_801F0BB4[3];
extern u8 D_801F0FE0;
extern s32 D_801F0DEC;
extern u8 D_80213781;
extern u8 D_80213782;
extern u8 overlay_a_icache_text_start[];
extern u8 overlay_a_icache_data_start[];
extern u8 overlay_a_dcache_data_start[];
extern u8 overlay_a_dcache_bss_start[];
extern u8 overlay_a_dma_rom_start[];
extern u8 overlay_a_dma_rom_end[];
extern u8 overlay_a_dma_text_start[];
extern u8 overlay_a_bss_start[];
extern u8 overlay_a_bss_end[];
extern u8 overlay_188b60_icache_text_start[];
extern u8 overlay_188b60_icache_data_start[];
extern u8 overlay_188b60_dcache_data_start[];
extern u8 overlay_188b60_dcache_bss_start[];
extern u8 overlay_188b60_dma_rom_start[];
extern u8 overlay_188b60_dma_rom_end[];
extern u8 overlay_188b60_dma_text_start[];
extern u8 overlay_188b60_bss_start[];
extern u8 overlay_188b60_bss_end[];
extern s32 D_801F0E04;
extern MapSelection D_801F0E00;
extern u8 D_800E9C16;
extern s32 D_801F36C4[];
extern f32 D_801F0DA0;
extern f32 D_801F0DA4;
extern void *D_8018F500;
extern u8 D_801971F2[];
extern u8 D_80193BD1[];
extern u8 D_801F1077[];
extern u8 D_801F3600;
extern f32 D_801F0DC8;
extern f32 D_801F0DCC;
extern f32 D_801F0DD0;
extern f32 D_801F3A38;
extern s32 D_801F0DF4;
extern u8 D_800E7AC2[];
extern u8 D_800E7AC3;

static const double D_801EE410;
static const char D_801EE418[32];

extern MenuEntry D_801F3A70[];
extern MenuEntry D_801E8690[];
extern MenuEntry D_801E8C78[];
extern MenuEntry D_801E89F0[];
extern MenuEntry D_801E89A8[];
extern MenuEntry D_801E8A80[];
extern MenuEntry D_801E8840[];
extern MenuEntry D_801E8864[];
extern MenuEntry D_801E8E60[];
extern s32 D_801E8CD0[];
extern s32 D_801E8D14[];
extern s32 D_801E8D74[];
extern s32 D_801E8DC4[];
extern s32 D_801E8DFC[];
extern s32 D_801E8CF4[];
extern s32 D_801E8FC8[];
extern s32 D_801E8FA4[];
extern s32 D_801E8FEC[];
extern s32 D_801E8C9C[];
extern u8 D_801F0FE1[];
extern u8 D_80210219;
extern u8 D_80214EB8[];
extern u8 D_80214EB9;
extern s8 D_801F0E0E;
extern UnitLink D_801969B0[];
extern s8 D_801F0E0F;
extern u8 D_80214A66;
extern s32 D_80186FF0;
extern s32 D_801F1074;
extern s32 D_801F36CC;
extern s32 D_801F36C8;
extern float D_801F0D9C[];
extern u8 D_80214A61;
extern u8 D_80214A62;
extern u8 D_80214A63;
extern s8 D_801F1039[];
extern u8 D_801F1052[];
extern u16 D_801F1042[];
extern u8 D_80214A60;
extern s32 D_801EACC4;

static s32 D_801F0B10;
static s32 D_801F0B14;
static s32 D_801F0B18;

extern u8 D_801969BA[][11];
extern u8 D_80213780[];
extern MapBounds D_801F0D98;
extern u8 D_801969B9[][11];
extern s32 D_801F1070;
extern s32 D_801951A8;
extern MapRecord D_801951C8[];
extern UnitBank D_801910F0;
extern UnitBank g_map_unit_pool;
extern MapState D_801936E8;
extern MapState D_801F0D90;
extern CameraState D_80193B60;
extern CameraState *D_8018F58C;
extern s32 D_801F0CA4;
extern void *D_8018F504;
extern void *D_8018F508;
extern u8 D_801F0E10;
extern char D_801EE460[];
extern s16 D_801F36D0;
extern s32 D_801F0DE0[];
extern s8 D_801F3680;
extern s8 D_801F3674;
extern s8 D_801F0E11;
extern s8 D_801F0FDF[];
extern u8 D_8019EE40;
extern u8 D_801F0E07;
extern u16 D_801E7D62;
extern u8 D_801F105E[];
extern u8 D_801F1078[];
extern s32 D_801F36C0[];
extern States D_801F0E12[];
extern s8 D_801F0E13;
extern u16 *D_800E8108;

extern void stage_map_clear_all_unit_paths(void);
extern void stage_update_units_fatigue_and_recovery(void);
extern void func_0015DF10(u32);
extern void func_00105CC0(s32);
extern s32 stage_map_open_ordered_selection_list(void *, s32 *, s32);
extern s32 stage_map_open_unit_and_site_list(u8);
extern void stage_site_dispatch_with_owner_faction(s32);
extern void os_inval_icache(void *, s32);
extern void os_inval_dcache(void *, s32);
extern void func_0002de50(u32, u8 *, u32);
extern void memset_00023780(void *, s32);
extern void func_0013A3D8(Q7Unit *, s32);
extern int func_801DD280(u32);
extern int func_801DD208(void);
extern f32 hypotf(f32, f32);
extern s32 stage_is_id_3f_to_42(void);
extern s32 func_0005c110(s32);
extern s32 func_801DD244(void);
extern void func_0005c090(s32, s32);
extern void stage_map_open_command_menu(u8, s32 *, u8, u8);
extern s32 func_00131660(void);
extern void func_00106F34(RuntimeUnit *);
extern void func_00109C04(void);
extern void map_unit_init_pursuit_mode(void *);
extern void map_unit_init_avoidance_mode(void *);
extern int map_unit_index_below_limit_or_minus_one(int);
extern int stage_map_check_cell_passable(float, float, int);
extern void func_00019e10(void);
extern void func_001495D4(void);
extern void map_unit_clear_opposing_pursuit_and_event_slot(struct RuntimeUnit *);
extern void *resource_free(void *);
extern void stage_prepare_battle_clash(s32, s32);
extern s32 func_0004813c(s32);
extern void func_80214F80(void);
extern s32 func_000f7e5c(s32, u8);
extern void stage_map_open_deployment_list(void);
extern s32 func_00108AA0(f32, f32, s32);

void stage_map_clear_selected_unit_route(s32 copyByte92);

/* === Idle input and map selection === */
/*
 * Dispatch requests before reading input. A request that takes over the map ends this
 * call. Otherwise process controls and run unit steps if the final pause and lock
 * checks permit.
 *
 * The map loop checks func_001390F0 first. Defeat modes 1 and 2 test HQ and
 * protagonist. Mode 2 also loses at or past the deadline. Protagonist failure overrides
 * HQ loss, which overrides timeout. Defeat precedes victory mode 1 (boss) or 2 (zero
 * active nonplayer count). Flag 0x11 or stage 0x3F suppresses this victory path.
 */
void stage_map_update_idle_input_and_units(void)
{
    /* Retail reserves eight bytes above the outgoing argument area. */
    u32 frame_space[2];
    s32 index;
    MapLocation *site;
    if (!(D_801F365D & 2) && !D_801F3610) {
        stage_map_dispatch_pending_unit_requests();
        if (D_801F0DFC || D_801F0DE0[0]) return;
    }
    /*
     * Input 15 toggles the HUD ahead of input 3 for pause. The next input block is
     * independent.
     */
    if (*D_800C4BDC & D_801F0CA0[15]) {
        D_801F105F[0] ^= 1;
        func_0015DF10(6);
    } else if ((*D_800C4BDC & D_801F0CA0[3]) && !D_801F3610) {
        if (D_801F365D & 2) D_801F365D &= ~2;
        else D_801F365D |= 2;
        func_0015DF10(0x2d6);
    }
    /* Require zoom speed zero and no lock for menu, cursor and list actions. */
    if (D_801AB850->speed == 0.0f && !D_801F3610) {
        if (*D_800C4BDC & D_801F0CA0[11]) {
            D_801F0DE0[0] = 3;
            D_801F0FE0 = 0;
            D_801F365D |= 1;
            func_0015DF10(6);
        } else if (*D_800C4BDC & D_801F0CA0[0]) {
            if (*D_801F0BB0[0] != -1 || D_801F0BA8[0] != -1) {
                stage_map_clear_all_unit_paths();
                D_801F0BB0[0] = stage_map_expand_and_sort_unit_list(D_801F0BB0[0], 1);
                D_801F0DE0[0] = 7;
                D_801F0DF0 = 0;
                D_801F365D |= 1;
                index = 0;
                if (D_801F0BB0[0][0] != -1) {
                    do {
                        ++index;
                    } while (D_801F0BB0[0][index] != -1);
                }
                /* The unit list ends at -1. A site contributes one more choice. */
                index += D_801F0BA8[0] != -1;
                D_801F0DF8[0] = index;
                site = D_801F0BA8[0] == -1 ? 0 : &D_801951B0[D_801F0BA8[0]];
                /*
                 * Multiple hits open the chooser. For a single hit, camera action 2
                 * distinguishes units from sites encoded as 100 plus the site index.
                 */
                if (D_801F0DF8[0] >= 2) {
                    stage_map_clear_all_unit_paths();
                    stage_map_open_ordered_selection_list(site, D_801F0BB0[0], -1);
                } else if (*D_801F0BB0[0] != -1) {
                    D_801F3658 = *D_801F0BB0[0];
                    stage_map_begin_camera_action(D_801F0BB4[0], D_801F0BB4[1], D_801F0BB4[2], D_8018F58C, 2);
                    D_801F3A30 = D_801F3658;
                } else {
                    D_801F3658 = -1;
                    stage_map_begin_camera_action(D_801F0BB4[0], D_801F0BB4[1], D_801F0BB4[2], D_8018F58C, 2);
                    D_801F3A30 = D_801F0BA8[0] + 100;
                }
                func_0015DF10(6);
            }
        } else if (*D_800C4BDC & (D_801F0CA0[10] | D_801F0CA0[2])) {
            D_801F0DE0[0] = 14;
            D_801F365D |= 1;
            stage_map_clear_all_unit_paths();
            stage_map_open_unit_and_site_list(0);
        }
    }
    /*
     * Recheck pause after input. Opening a menu alone does not skip the D_800E9C13 + 1
     * steps. Nonzero D_801F105A limits fatigue and recovery to the first iteration
     * while unit updates continue.
     */
    if (!(D_801F365D & 2) && !D_801F3610) {
        s32 steps = D_800E9C13 + 1;
        if (!steps) steps = 1;
        index = 0;
        if (steps != 0) {
            do {
                /*
                 * In state zero, stage_unit_tick_fatigue adds 2 to +0xB6 for eligible
                 * movement, or 3 for solo type 1. Item 0x1A halves the integer step.
                 * Above 180 it subtracts 180 and increments eligible character fatigue.
                 * Night (before 6 or from 18) adds a separate 1 and tests again.
                 *
                 * Without a gain event, stage_unit_tick_rest_recovery checks
                 * inactivity, camp and site conditions. Stationary legion members can
                 * use their stationary lead's site with flag 0x02 for players or 0x04
                 * otherwise. Rest subtracts 3 (6 with item 0x1B) and another 2 at
                 * night. Underflow resets to 180 and lets eligible characters lose 2
                 * fatigue and regain 1 HP within their limits.
                 */
                if (!D_801F105A) stage_update_units_fatigue_and_recovery();
                else if (!index) stage_update_units_fatigue_and_recovery();
                /*
                 * In func_00105CC0, a wake request takes priority for wakeable squads
                 * from index 30 without displacement. An ESET gate result of 0 leaves
                 * the node unchanged, 0xFF removes the unit and other positive results
                 * select a new node.
                 *
                 * For AI edits, eset_resolve_section2_gate evaluates conditions. Nodes
                 * 4 through 19 use Section 2 rows. Kind 2 checks room under 15 active
                 * units, including the legion size. In eset_apply_section2_node, kind 0
                 * sets movement bytes, kind 1 publishes up to three points and kind 2
                 * clears active and deployed flags.
                 */
                func_00105CC0(D_800E7AB9);
            } while (++index < steps);
        }
    }
}

/*
 * Handle state 7. For multiple hits, wait for the result byte, refocus on a unit or
 * site, ignore type 2 and cancel on 0xFF. The direct branches load the site or unit
 * overlay as needed.
 */
void stage_map_handle_unit_or_site_selection(void)
{
    float point[3];
    MapUnit *unit;

    if (D_801F0DF8[0] >= 2) {
        if (D_80213780[0]) {
            switch (D_80213781) {
            case 0xff:
                D_801F3658 = -1;
                D_801F0DE0[0] = 0;
                D_801F0DE8[0] = 0;
                D_801F365D &= ~1;
                break;
            case 1:
                /*
                 * This site choice uses the current cursor site. Unit choices use the
                 * returned index.
                 */
                D_801F3658 = -1;
                func_0012EA80(D_801F0BA8[0], point);
                stage_map_begin_camera_action(point[0], point[1], point[2], D_8018F58C, 2);
                D_801F3A30 = D_801F0BA8[0] + 100;
                break;
            case 0:
                D_801F3658 = D_80213782;
                unit = g_map_unit_ptrs[D_801F3658];
                stage_map_begin_camera_action(unit->pos[0], unit->pos[1], unit->pos[2], D_8018F58C, 2);
                D_801F3A30 = D_801F3658;
                break;
            case 2:
                break;
            }
        }
    } else if (D_801F0BA8[0] != -1) {
        /*
         * Refresh the code and data ranges and clear overlay BSS before dispatching the
         * site's owner and faction.
         */
        os_inval_icache(overlay_a_icache_text_start, overlay_a_icache_data_start - overlay_a_icache_text_start);
        os_inval_dcache(overlay_a_dcache_data_start, overlay_a_dcache_bss_start - overlay_a_dcache_data_start);
        func_0002de50((u32)overlay_a_dma_rom_start, overlay_a_dma_text_start,
            (u32)overlay_a_dma_rom_end - (u32)overlay_a_dma_rom_start);
        if (&overlay_a_bss_start[0] != &overlay_a_bss_end[0])
            memset_00023780(overlay_a_bss_start, overlay_a_bss_end - overlay_a_bss_start);
        stage_site_dispatch_with_owner_faction((u16)D_801F0BA8[0]);
        D_801F0DF0 = 0;
        D_801F0DE0[0] = 10;
        D_801F365D |= 1;
    } else {
        D_801F3658 = *D_801F0BB0[0];
        if (D_801F3658 >= 30) {
            os_inval_icache(overlay_188b60_icache_text_start, overlay_188b60_icache_data_start - overlay_188b60_icache_text_start);
            os_inval_dcache(overlay_188b60_dcache_data_start, overlay_188b60_dcache_bss_start - overlay_188b60_dcache_data_start);
            func_0002de50((u32)overlay_188b60_dma_rom_start, overlay_188b60_dma_text_start,
                (u32)overlay_188b60_dma_rom_end - (u32)overlay_188b60_dma_rom_start);
            if (&overlay_188b60_bss_start[0] != &overlay_188b60_bss_end[0])
                memset_00023780(overlay_188b60_bss_start, overlay_188b60_bss_end - overlay_188b60_bss_start);
            D_801F0DE0[0] = 20;
            D_801F365D |= 1;
        }
        {
            s32 index = D_801F3658;
            /*
             * This write also follows the state 20 write for indices at least 30.
             * Camera action 2 has its own path that can retain state 20.
             */
            D_801F0DE0[0] = 4;
            /* KMC barrier: preserves state store scheduling ahead of unit lookup. */
            do {} while (0);
            D_801F0FE1[0] = map_unit_get_command_menu_mode(g_map_unit_ptrs[index]);
        }
        D_801F0FE0 = 0;
        D_801F0FDF[0] = 0;
        D_801F0DEC = 0;
        D_801F0DF0 = 0;
        D_801F365D |= 1;
    }
}

#define FIELD(p, type, offset) (*(type *)((u32)(p) + (offset)))

/* === Route targets under the cursor === */
/*
 * Resolve camera action 0x18 using the saved hit count. Zero returns to editing. One
 * resolves a site in mode 0 or the first listed unit. Other counts resume state 8 for
 * the chooser.
 */
void stage_map_resolve_route_target_after_camera(void)
{
    s32 state = D_801F0DF8[0];
    MapUnit *unit;
    MapUnit *other;
    s32 *initial_pointer;
    s32 selected;
    s32 first_index;
    /* Retail reserves sixteen scratch bytes; only three coordinates are used. */
    f32 point[4];
    /* These exclusive paths share the real flag-mask and call-result phases.
     * Separate scalars change KMC GCC 2.7.2 register allocation. */
    s32 word_work;

    if (state == 0) {
        D_801F0DE0[0] = 1;
        D_801F365D &= 0xFE;
        return;
    }
    if (state != 1) {
        D_801F0DE0[0] = 8;
        return;
    }
    unit = g_map_unit_ptrs[D_801F3658];
    if (D_801F105E[0] == 0 && (first_index = D_801F0BA8[0]) != -1) {
        f32 scaled0, scaled1;
        u8 byte_state;
        u32 point_index, byte_index;
        selected = first_index;
        func_0012EA80_row(first_index, point);
        /*
         * Choosing the occupied site as the first point clears the order. A legion also
         * saves the selected slot and row.
         */
        if (unit->field_20 == 0 && unit->location == selected) {
            if (!(unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER))
                goto reset_unit;
            goto legion_follower;
        }
        /*
         * Flatten the projected cell as 64 * row + column after truncating each
         * coordinate.
         */
        scaled0 = (point[2] - D_801F0D9C[0]) * 64.0f / (D_801F0DA4 - D_801F0D9C[0]);
        scaled1 = (point[0] - D_801F0D98.min_x) * 64.0f / (D_801F0DA0 - D_801F0D98.min_x);
        D_801F36C4[unit->field_20] = ((s32)scaled0 << 6) + (s32)scaled1;
        byte_index = unit->field_20;
        /*
         * Site tags store the low byte of site - 128. The site flag 0x200 replaces unit
         * target bit 4.
         */
        unit->bytes_bb[2 + byte_index] = selected - 128;
        point_index = unit->field_20;
        UNIT_WAYPOINTS(unit)[point_index].x = point[0];
        point_index = unit->field_20;
        UNIT_WAYPOINTS(unit)[point_index].y = point[1];
        point_index = unit->field_20;
        UNIT_WAYPOINTS(unit)[point_index].z = point[2];
        ++unit->field_20;
        byte_state = D_801F365D;
        word_work = ~4;
        unit->flags = (unit->flags & word_work) | 0x200;
        D_801F0DE0[0] = 1;
        D_801F365D = byte_state & 0xFE;
        return;
    }

    /* Cache the initial view; the append path later rereads the pointer object. */
    initial_pointer = D_801F0BB0[0];
    other = g_map_unit_ptrs[*initial_pointer];
    point[0] = other->pos[0];
    point[1] = other->pos[1];
    point[2] = other->pos[2];
    if (*initial_pointer != D_801F3658)
        goto append_other;
    if (unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER)
        goto legion_follower;
    /*
     * Selecting the same solo unit can yield a timed region action. Zero just clears
     * its route.
     */
    selected = (u8)func_801E5730(unit);
    if (selected == 0)
        goto reset_unit;
    /*
     * This camera path clears the route before either dialog. Mode 2 uses channel zero
     * in state 45, mode 1 uses state 9. Both defer registration to action 14.
     */
    stage_map_clear_selected_unit_route(0);
    if (D_800E9C16 == 2) {
        u32 source_byte;
        D_801F0DE0[0] = 45;
        D_801F0DE8[0] = 0;
        D_801F36D0 = 366;
        D_8018F500 = map_unit_get_squad_leader_or_first_member(unit);
        D_801F3680 = 14;
        D_801F365D |= 1;
        source_byte = unit->squad_index;
        D_801F0E04 = selected;
        D_801F0E00.slot = source_byte;
        stage_map_clear_all_unit_paths();
        word_work = func_801DCF90(unit);
        /*
         * Use the squad's first member ID from a 25 byte row to select a byte in a 56
         * byte character row.
         */
        func_000ec838(0, (u16)((u16)D_801F36D0 + word_work), 160, 120, 160, 50,
                     D_80193BD1[D_801971F2[unit->squad_index * 25] * 56], 0, 0);
        return;
    }
    if (D_800E9C16 == 1) {
        u32 source_byte;
        D_801F0DE0[0] = 9;
        D_801F0DE8[0] = 0;
        D_801F36D0 = 44;
        D_8018F500 = map_unit_get_squad_leader_or_first_member(unit);
        D_801F3680 = 14;
        D_801F3674 = 2;
        D_801F365D |= 1;
        source_byte = unit->squad_index;
        D_801F0E04 = selected;
        D_801F0E00.slot = source_byte;
        return;
    }
    /*
     * Immediate registration reads the low byte of the unit argument at +0x7C. The
     * dialogs instead save the returned code in D_801F0E04.
     */
    func_0013A3D8((Q7Unit *)unit, ((u8 *)&unit->words_7c[0])[3]);
    func_001072B8(unit);
    unit->bytes_90[0] = 0;
    unit->bytes_90[2] = 0;
    unit->bytes_90[1] = 0;
    unit->words_7c[2] = -1;
    unit->words_7c[1] = -1;
    unit->flags &= ~0x800000;
    return;

reset_unit:
    stage_map_clear_selected_unit_route(0);
    return;

legion_follower:
    /*
     * Preserve the unit index and legion row before route clearing drops the current
     * selection.
     */
    unit->bytes_b4[1] = 0xFF;
    D_801F365D |= 1;
    D_801F0E00.slot = D_801F3658;
    D_801F0E04 = func_0012E968(unit);
    stage_map_clear_selected_unit_route(0);
    return;

append_other:
    {
        f32 scaled0, scaled1;
        u32 byte_state;
        s32 picked;
        u32 point_index, byte_index;
        scaled0 = (other->pos[2] - D_801F0D9C[0]) * 64.0f / (D_801F0DA4 - D_801F0D9C[0]);
        scaled1 = (other->pos[0] - D_801F0D98.min_x) * 64.0f / (D_801F0DA0 - D_801F0D98.min_x);
        D_801F36C4[unit->field_20] = ((s32)scaled0 << 6) + (s32)scaled1;
        point_index = unit->field_20;
        UNIT_WAYPOINTS(unit)[point_index].x = point[0];
        point_index = unit->field_20;
        UNIT_WAYPOINTS(unit)[point_index].y = point[1];
        point_index = unit->field_20;
        UNIT_WAYPOINTS(unit)[point_index].z = point[2];
        byte_index = unit->field_20;
        /*
         * A unit waypoint stores 0x40 plus the index as a tag and the unmodified index
         * at +0x80.
         */
        unit->bytes_bb[2 + byte_index] = *D_801F0BB0[0] + 64;
        ++unit->field_20;
        byte_state = D_801F365D;
        picked = *D_801F0BB0[0];
        unit->flags = (unit->flags | 4) & ~0x200;
        D_801F365D = byte_state & 0xFE;
        unit->words_7c[1] = picked;
        D_801F0DE0[0] = 1;
    }
}

#define TERRAIN FIELD(unit, u8, 0xBD + unit->field_20)
#define GRID(value, low, high, extent) (((value) - (low)) * (extent) / ((high) - (low)))
/* The camera call passes the third coordinate in an integer argument register. */
#define CURSOR_COMPONENT(symbol) (((CoordinateWord *)&(symbol))->value)

/*
 * Handle state 8. Append ground immediately for zero hits and defer one hit to camera
 * action 24. With several hits, only a ready type 0 choice selects a unit. Type 255
 * resumes editing.
 */
void stage_map_handle_route_cursor_selection(void)
{
    MapUnit *unit = g_map_unit_ptrs[D_801F3658];
    MapUnit *other;
    s32 selected, dialog_offset;
    void *camera;
    u32 flags, clear_mask;
    f32 point[4];
    f32 location[4];

    if (D_801F0DF8[0] == 0) {
        u32 point_offset;
        f32 row, column;
        u8 *indices, first, second;
        u8 **layers, *primary, *alternate, *cell, *terrain;

        D_801F0DE8[0] = 3;
        stage_map_begin_camera_action(CURSOR_COMPONENT(D_801F0DC8), CURSOR_COMPONENT(D_801F0DCC),
                      CURSOR_COMPONENT(D_801F0DD0), D_8018F58C, 24);
        /*
         * Keep the passability result as the editor cell and store XYZ at a stride of
         * 12 bytes.
         */
        D_801F36C4[unit->field_20] = D_801F0DF4;
        point_offset = unit->field_20 * 12;
        FIELD(unit, f32, 0x28 + point_offset) = (*(float *)0x801F0DC8u);
        point_offset = unit->field_20 * 12;
        FIELD(unit, f32, 0x30 + point_offset) = (*(float *)0x801F0DD0u);
        point_offset = unit->field_20 * 12;
        FIELD(unit, f32, 0x2C + point_offset) = (*(float *)0x801F0DCCu);
        /*
         * Project XZ again on the 256 grid. The resource selectors at +0x32 and +0x33
         * pick the fine and coarse tile maps.
         */
        row = GRID(D_801F0DD0, D_801F0D9C[0], D_801F0DA4, 256.0f);
        column = GRID(D_801F0DC8, D_801F0D98.min_x, D_801F0DA0, 256.0f);
        indices = D_800E7AC2;
        first = *indices;
        second = D_800E7AC3;
        layers = (u8 **)((u32)indices - 0x32);
        primary = layers[first];
        alternate = layers[second];
        cell = primary + (((u32)(s32)row << 8) + (s32)column);
        terrain = (u8 *)unit + unit->field_20 + 0xBD;
        /*
         * func_801DD280 selects the coarse cell for fine tiles 0, 2, 8, 16 through 19
         * and 23. Otherwise keep the fine tile.
         */
        *terrain = func_801DD280(*cell) ? alternate[D_801F0DF4] : *cell;
        if (D_801F0BA8[0] != -1) {
            func_0012EA80_row(D_801F0BA8[0], location);
            /*
             * A site strictly within one quarter of D_801F3A38 forces tag 15. Only the
             * no site path substitutes 11 or 3 for 15.
             */
            if (hypotf(D_801F0DC8 - location[0], D_801F0DD0 - location[2]) <
                D_801F3A38 * D_801EE410)
                TERRAIN = 15;
        } else if (TERRAIN == 15) {
            TERRAIN = func_801DD208() ? 11 : 3;
        }
        ++unit->field_20;
        /* A ground point clears both target flags even when its terrain tag is 15. */
        unit->flags &= ~4;
        unit->flags &= ~0x200;
        D_801F1077[unit->field_20] = 0;
        return;
    }

    D_801F365D |= 1;
    if (D_801F0DF8[0] == 1) {
        /*
         * The single hit is resolved after camera movement by
         * stage_map_resolve_route_target_after_camera.
         */
        stage_map_begin_camera_action(CURSOR_COMPONENT(D_801F0DC8), CURSOR_COMPONENT(D_801F0DCC),
                      CURSOR_COMPONENT(D_801F0DD0), D_8018F58C, 24);
        return;
    }
    if (!D_80213780[0])
        return;
    switch (D_80213781) {
    case 255:
        D_801F0DE0[0] = 1;
        D_801F365D &= 0xFE;
        return;
    case 0:
        break;
    default:
        return;
    }
    other = g_map_unit_ptrs[D_80213782];
    point[0] = other->pos[0];
    point[1] = other->pos[1];
    point[2] = other->pos[2];
    if (D_80213782 != D_801F3658)
        goto append_other;
    if (unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER)
        goto legion_follower;
    /*
     * For self selection from the chooser, a valid timed action goes directly to
     * presentation or registration. Zero and legion selections use the route reset
     * paths.
     */
    selected = (u8)func_801E5730(unit);
    if (selected == 0)
        goto reset_unit;
    if (D_800E9C16 == 2) {
        u32 source_byte;
        D_801F0DE0[0] = 45;
        D_801F0DE8[0] = 0;
        D_801F36D0 = 366;
        D_8018F500 = map_unit_get_squad_leader_or_first_member(unit);
        D_801F3680 = 14;
        D_801F365D |= 1;
        source_byte = unit->squad_index;
        D_801F0E04 = selected;
        D_801F0E00.slot = source_byte;
        stage_map_clear_all_unit_paths();
        dialog_offset = func_801DCF90(unit);
        func_000ec838(0, (u16)((u16)D_801F36D0 + dialog_offset), 160, 120, 160, 50,
                     D_80193BD1[D_801971F2[unit->squad_index * 25] * 56], 0, 0);
        return;
    }
    if (D_800E9C16 == 1) {
        u32 source_byte;
        D_801F0DE0[0] = 9;
        D_801F0DE8[0] = 0;
        D_801F36D0 = 44;
        D_8018F500 = map_unit_get_squad_leader_or_first_member(unit);
        D_801F3680 = 14;
        D_801F3674 = 2;
        D_801F365D |= 1;
        source_byte = unit->squad_index;
        D_801F0E04 = selected;
        D_801F0E00.slot = source_byte;
        return;
    }
    /*
     * Read the stored request argument for the immediate action, then clear path data
     * and both target indices.
     */
    func_0013A3D8((Q7Unit *)unit, ((u8 *)&unit->words_7c[0])[3]);
    func_001072B8(unit);
    unit->bytes_90[0] = 0;
    unit->bytes_90[2] = 0;
    unit->bytes_90[1] = 0;
    unit->words_7c[2] = -1;
    unit->words_7c[1] = -1;
    unit->flags &= ~0x800000;
    return;

reset_unit:
    stage_map_clear_selected_unit_route(0);
    return;

legion_follower:
    unit->bytes_b4[1] = 0xFF;
    D_801F365D |= 1;
    D_801F0E00.slot = D_801F3658;
    D_801F0E04 = func_0012E968(unit);
    stage_map_clear_selected_unit_route(0);
    return;

append_other:
    {
        f32 grid_row, grid_column;
        s32 picked;
        u32 coordinate_offset, byte_index;

        /*
         * A different unit supplies both the coarse cell and a snapshot of its
         * position.
         */
        grid_row = GRID(other->pos[2], D_801F0D9C[0], D_801F0DA4, 64.0f);
        grid_column = GRID(other->pos[0], D_801F0D98.min_x, D_801F0DA0, 64.0f);
        D_801F36C4[unit->field_20] = ((u32)(s32)grid_row << 6) + (s32)grid_column;
        coordinate_offset = unit->field_20 * 12;
        FIELD(unit, f32, 0x28 + coordinate_offset) = point[0];
        coordinate_offset = unit->field_20 * 12;
        FIELD(unit, f32, 0x2C + coordinate_offset) = point[1];
        coordinate_offset = unit->field_20 * 12;
        FIELD(unit, f32, 0x30 + coordinate_offset) = point[2];
        byte_index = unit->field_20;
        /*
         * Set explicit targeting and focus the new endpoint. Reset the hit count before
         * the camera callback so it does not append again.
         */
        unit->bytes_bb[2 + byte_index] = ((struct { u8 id; } *)&D_80213782)->id + 64;
        ++unit->field_20;
        picked = D_80213782;
        clear_mask = ~0x200u;
        flags = unit->flags | 4;
        /* KMC barrier: preserves camera load scheduling between flag ops. */
        do {
            camera = D_8018F58C;
        } while (0);
        flags &= clear_mask;
        unit->flags = flags;
        unit->words_7c[1] = picked;
        D_801F0DE0[0] = 1;
        D_801F0DE8[0] = 3;
        {
            u32 last_point_offset = (unit->field_20 - 1) * 12;
            stage_map_begin_camera_action(FIELD(unit, f32, 0x28 + last_point_offset),
                          FIELD(unit, f32, 0x2C + last_point_offset),
                          FIELD(unit, f32, 0x30 + last_point_offset), camera, 24);
        }
    }
    D_801F0DF8[0] = 0;
    D_801F3600 = 1;
    D_801F1077[unit->field_20] = 0;
}

/* === Command menus === */
/*
 * Return whether u represents squad zero. For a legion, test its first squad instead of
 * the selected member. Command 11 applies this same exclusion.
 */
s32 map_unit_effective_squad_is_zero(u32 *u) {
    u8 v;
    if (!(*u & 0x40)) {
        v = ((u8 *)u)[4];
    } else {
        v = D_801969BA[func_0012E968(u)][0];
    }
    return v == 0;
}

/*
 * MEMBER_NUMBER addresses squads[0] of an 11 byte legion row. Adjustment tracks
 * inserted rows minus skipped rows as the input index advances.
 */
#define MEMBER_NUMBER(unit) D_801969B0[func_0012E968(unit)].unit_number
#define MEMBER_UNIT(unit) g_map_unit_ptrs[MEMBER_NUMBER(unit)]
#define ENTRY D_801F3A70[input_index + adjustment]
#define COPY_ENTRY(src) bcopy((src), &ENTRY, sizeof(ENTRY))
#define APPEND_ENTRY(src) do { \
    COPY_ENTRY(src); \
    ENTRY.index = input_index + adjustment; \
    ++adjustment; \
} while (0)
#define LOCATION_FLAGS D_801951B0[location].flags

/*
 * Build and poll the selected unit's menu in state 4. Mode determines the source list,
 * then route, camp and site tests filter or expand it. Return 2 if mode 8 and choice 1
 * hold after the callback, otherwise zero.
 */
s32 stage_map_update_unit_command_menu(void)
{
    /* The return value is the word at sp+0x14 in the retail 0x58-byte frame. */
    struct { s32 reserved0, value, reserved8[3]; } reply;
    s32 selected_second_command = 2;
    /* This work value holds the command, then the matching-unit flags. */
    s32 command_flags;
    MenuEntry *standard = D_801E89A8;
    s32 *commands = 0;
    MapUnit *unit;
    s32 input_index, adjustment, location;
    MapUnit *other;
    MenuEntry *entries;
    u8 selection;

    D_80210219 = 17;
    reply.value = 0;
    D_801F365D |= 1;
    unit = g_map_unit_ptrs[D_801F3658];
    /*
     * map_unit_get_command_menu_mode normally gives solo units 1, campers 2 and
     * unavailable first characters 9. Legions normally use 3, switching to 4 if any
     * squad camps. HQ variants 5 and 6 require a first member ID other than 1.
     */
    switch (*D_801F0FE1) {
    case 2: commands = D_801E8CD0; break;
    case 3: commands = D_801E8D14; break;
    case 4: commands = D_801E8D74; break;
    case 5: commands = D_801E8DC4; break;
    case 6: commands = D_801E8DFC; break;
    case 9: commands = D_801E8CF4; break;
    case 8:
        /*
         * Mode 8 uses the main menu list selection. Mode 7 substitutes a fixed table
         * after the build.
         */
        if (stage_is_id_3f_to_42()) commands = D_801E8FC8;
        else if (func_0005c110(17)) commands = D_801E8FEC;
        else commands = D_801E8FA4;
        break;
    case 1:
    case 7: commands = D_801E8C9C; break;
    case 0: func_00023940(D_801EE418); break;
    }

    location = -1;
    input_index = 0;
    adjustment = 0;
    for (; commands[input_index] != -1; ++input_index) {
        if (commands[input_index] == 10) {
            /*
             * Command 10 inserts a solo row and retains the ordinary route entry for a
             * populated route. A legion tests its lead's route and skips the solo row.
             */
            if (!(unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER)) {
                COPY_ENTRY(D_801E8C78);
                ENTRY.index = input_index + adjustment;
                if (((unit->flags & 0x42) == 2 && unit->field_20) ||
                    ((unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) && (MEMBER_UNIT(unit)->flags & 2))) {
                    ++adjustment;
                    COPY_ENTRY(&D_801E8690[commands[input_index]]);
                }
            } else {
                MapUnit *member = MEMBER_UNIT(unit);
                if (!(member->flags & 2)) { --adjustment; continue; }
                if (!member->field_20) { --adjustment; continue; }
                COPY_ENTRY(&D_801E8690[commands[input_index]]);
            }
        } else {
            command_flags = commands[input_index];
            if (command_flags == 11) {
                int skip;
                if (!(unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER)) skip = unit->squad_index == 0;
                else skip = MEMBER_NUMBER(unit) == 0;
                if (skip) { --adjustment; continue; }
            }
            /*
             * Suppress 18 in camp and omit 12 and 13. For manual camp,
             * stage_map_cmd_enter_camp rejects tiles 8 and 16 through 18, or a
             * stationary squad or lead at a liberated site. The maximum fatigue of
             * living characters in the squad or legion must reach 10 to enter and fall
             * below 90 for stage_map_cmd_exit_camp.
             */
            if (commands[input_index] == 18 && (unit->flags & MAP_UNIT_FLAG_CLASH_ALT)) {
                --adjustment;
                continue;
            }
            if (commands[input_index] == 12 || commands[input_index] == 13) {
                --adjustment;
                continue;
            }
            COPY_ENTRY(&D_801E8690[commands[input_index]]);
        }

        /*
         * Template index 39 marks the insertion point. A first character with HP and no
         * petrification can expose site commands while unrouted. For a legion the lead
         * must also be unrouted and supplies the site.
         */
        if ((ENTRY.index == 39) & (location == -1)) {
            if (!(unit->flags & 2) && func_0012DA10(unit) && !func_0012DA9C(unit)) {
                if (!(unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER)) location = unit->location;
                else {
                    other = MEMBER_UNIT(unit);
                    location = (other->flags & 2) ? -1 : other->location;
                }
            }
            if (location != -1 && !(unit->flags & MAP_UNIT_FLAG_CLASH_ALT)) {
                /*
                 * When func_801DD244 succeeds, a site lacking both ownership bits 2 and
                 * 4 gets a disabled row. Missing a companion below uses the same row
                 * and sets flag 30.
                 */
                if (func_801DD244() && !(LOCATION_FLAGS & 6)) {
disabled_entry:
                    COPY_ENTRY(D_801E89F0);
                    ENTRY.field0C = -1;
                    ENTRY.index = input_index + adjustment;
                    ENTRY.kind = 0;
                    ENTRY.field08 = 0;
                    ENTRY.field10 = -1;
                    ++adjustment;
                } else {
                    s32 i;
                    command_flags = 0;
                    /*
                     * Search slots 0 through 29 for another active, wakeable, unrouted
                     * squad at the same effective site. Legion members use their lead's
                     * location.
                     */
                    for (i = 0; i < 30; ++i) {
                        other = g_map_unit_ptrs[i];
                        if (unit->squad_index != i && (other->flags & 1) && (other->flags & 0x12) == 0x10) {
                            s32 other_location;
                            if (!(other->flags & 0x40)) other_location = other->location;
                            else other_location = MEMBER_UNIT(other)->location;
                            if (other_location != location) continue;
                            /*
                             * Mask 1 adds two companion rows. Mask 4 adds a third for
                             * an anchor paired with a solo squad or a member of its own
                             * legion.
                             */
                            command_flags |= 1;
                            if ((unit->flags & MAP_UNIT_FLAG_LEGION_ANCHOR) &&
                                (!(other->flags & 0x40) || func_0012E968(other) == func_0012E968(unit))) {
                                command_flags |= 4;
                            }
                        }
                    }
                    if (func_801DD244() && !command_flags) {
                        func_0005c090(30, 1);
                        goto disabled_entry;
                    } else {
                        /*
                         * Rows 0 and 2 are common. Row 1 depends on the stage test,
                         * then site bit 0x100 takes priority over 0x200.
                         */
                        APPEND_ENTRY(standard);
                        if (!func_801DD244()) APPEND_ENTRY(&standard[1]);
                        COPY_ENTRY(&standard[2]);
                        ENTRY.index = input_index + adjustment;
                        ++adjustment;
                        if (LOCATION_FLAGS & 0x100) { APPEND_ENTRY(&standard[3]); }
                        else if (LOCATION_FLAGS & 0x200) { APPEND_ENTRY(&standard[4]); }
                        if (command_flags) {
                            s32 first_slot = input_index + adjustment;
                            s32 next_slot;
                            bcopy(D_801E8A80, &D_801F3A70[first_slot], sizeof(ENTRY));
                            ++adjustment;
                            next_slot = input_index + adjustment;
                            D_801F3A70[first_slot].index = first_slot;
                            bcopy(&D_801E8A80[1], &D_801F3A70[next_slot], sizeof(ENTRY));
                            D_801F3A70[next_slot].index = next_slot;
                            ++adjustment;
                            if (command_flags & 4) APPEND_ENTRY(&D_801E8A80[2]);
                        }
                    }
                }
                /* Keep this command at the cursor while inserting entries. */
                --input_index;
                continue;
            }
            /*
             * Outside the site branch, insert a camp dependent row for a ready first
             * character. A nonnegative location prevents repeated insertion when
             * revisiting the same command.
             */
            if (func_0012DA10(unit) && !func_0012DA9C(unit)) {
                if (unit->flags & MAP_UNIT_FLAG_CLASH_ALT) COPY_ENTRY(D_801E8864);
                else COPY_ENTRY(D_801E8840);
                ENTRY.index = input_index + adjustment;
                ++adjustment;
                --input_index;
                if (location == -1) location = 0;
                continue;
            }
        }
        ENTRY.index = input_index + adjustment;
        if (ENTRY.kind == -1) ENTRY.index = -1;
    }
    entries = D_801F3A70;
    if (*D_801F0FE1 == 7) entries = D_801E8E60;
    /*
     * Open once, then poll the result byte. Cancel on 0xFF, wait on other high bit
     * values and dispatch the chosen row for an ordinary index.
     */
    if (!D_801F0E0E) {
        stage_map_clear_all_unit_paths();
        stage_map_open_command_menu(1, (s32 *)entries, D_801F0FE0, D_801F0FDF[0]);
        D_801F0E0E = 1;
    } else {
        /* The low byte of the adjacent menu-state pair is the observed selection. */
        selection = D_80214EB8[1];
        if ((selection & 255) == 255) {
            D_801F0E0E = 0;
            D_801F3658 = -1;
            D_801F0DE0[0] = 0;
            D_801F0DE8[0] = 0;
            D_801F365D &= ~1;
            func_0005c090(30, 0);
        } else if (!(selection & 128)) {
            s32 chosen = D_80214EB9;
            D_801F0E0E = 0;
            /* KMC keeps the menu base first in the indexed callback address. */
            (*(MenuAction *)((u32)&entries->select - (0U - (u32)chosen * sizeof(*entries))))();
            if (*D_801F0FE1 == 8 && D_80214EB9 == 1) {
                reply.value = selected_second_command;
            }
        }
    }
    return reply.value;
}

/*
 * Open the main menu on phase zero, then poll until cancel or a valid choice. After
 * dispatch, forward 2 or -1 from D_80186FF0 and return zero otherwise.
 */
s32 stage_map_update_main_command_menu(void)
{
    s32 result = 0;
    s8 *phase;
    phase = &D_801F0E0F;
    if (*phase == 0) {
        s32 *list;
        s32 count;
        /* Stages 0x3F through 0x42 take precedence over the flag 17 list. */
        if (stage_is_id_3f_to_42())
            list = D_801E8FC8;
        else if (func_0005c110(17))
            list = D_801E8FEC;
        else
            list = D_801E8FA4;
        count = 0;
        /* Slot 0x29 is conditional. Each accepted descriptor occupies 0x24 bytes. */
        if (*list != -1) {
            s32 pos = 0;
            do {
                /*
                 * Command 0x29 needs at least one event flag from 5 through 10. This
                 * project's memcpy takes the source first. Copy only admitted rows and
                 * preserve the -1 marker.
                 */
                if (list[pos] != 0x29 || func_00131660()) {
                    memcpy(&D_801E8690[list[pos]], &D_801F3A70[count], sizeof(MenuEntry));
                    D_801F3A70[count].index = count;
                    if (D_801F3A70[count].kind == -1)
                        D_801F3A70[count].index = -1;
                    ++count;
                }
                ++pos;
            } while (list[pos] != -1);
        }
        stage_map_clear_all_unit_paths();
        stage_map_open_command_menu(1, (s32 *)D_801F3A70, D_801F0FE0, 0);
        *phase = 1;
    } else {
        u32 selected = D_80214EB9;
        if ((u8)selected == 0xFF) {
            *phase = 0;
            D_801F3658 = -1;
            D_801F0DE0[0] = 0;
            D_801F0DE8[0] = 0;
            D_80214A66 = 0;
            D_801F365D &= ~1;
        } else if (!(selected & 0x80)) {
            *phase = 0;
            D_801F3A70[(u8)selected].select();
            if ((D_80186FF0 == 2) | (D_80186FF0 == -1))
                result = D_80186FF0;
        }
    }
    return result;
}

/* === Committing and clearing orders === */
/* The retail code addresses all four map bounds from the z minimum. */
#define MIN_X (*(float *)((u32)D_801F0D9C - sizeof(float)))
#define MIN_Z D_801F0D9C[0]
#define MAX_X D_801F0D9C[1]
#define MAX_Z D_801F0D9C[2]

/*
 * Strip site mode 0x200 at commit. Keep explicit target +0x80 only if unit target flag
 * 4 remains set.
 */
static __inline__ void clear_route_flags(MapUnit *unit)
{
    u32 flags, masked;
    {
        u32 entry_flags = unit->flags;
        u32 active = 4;
        if ((entry_flags & 0x204) == active)
            unit->flags = entry_flags | 4;
        flags = unit->flags;
        masked = flags & ~0x200;
        unit->flags = masked;
        if ((flags & active) != active)
            unit->flags = masked & ~4;
        flags = unit->flags;
        masked = flags & ~0x200;
        unit->flags = masked;
        if ((flags & active) != active)
            unit->words_7c[1] = -1;
    }
}

/*
 * Publish the selected unit's edited points, start at waypoint 1 and return to idle. A
 * nonzero restore copies all three saved order bytes before pursuit or avoidance
 * initialization. Committing also cancels the first matching timed action.
 */
void stage_map_commit_selected_unit_route(s32 restore)
{
    MapUnit *unit = g_map_unit_ptrs[D_801F3658];
    s32 i;
    u32 flags;
    /* Additional stack space in the retail frame. */
    volatile u8 frame_padding[16];
    u8 previous;
    u32 masked;
    u8 mode_flags;
    /*
     * Both commit and clear remove flag 0x800 from slots 30 through 49, then release
     * the selected unit's path resources.
     */
    func_00109C04();
    func_001072B8(unit);
    flags = unit->flags;
    /*
     * Unwind 0x2000 by restoring mode +0x91 from +0x98 and dropping the acquired
     * target.
     */
    if (flags & 0x2000) {
        masked = ~0x2000;
        masked &= flags;
        (*(volatile u32 *)&unit->flags) = masked;
        previous = (*(volatile u8 *)&unit->byte_98);
        unit->byte_98 = 0;
        masked = -1;
        unit->words_7c[2] = masked;
        unit->bytes_90[1] = previous;
        unit->float_9c = -1.0f;
    }
    /*
     * Discard the editor cells. Recompute committed cells from the actual XYZ points
     * with a 12 byte input stride and a 4 byte output stride.
     */
    D_801F36C4[0] = D_801F36C8 = D_801F36CC = -1;
    unit->word_24 = 1;
    for (i = 0; i < unit->field_20; i++) {
        u8 *cell = (u8 *)unit + i * 4;
        u8 *point = (u8 *)unit + i * 12;

        s32 row = (s32)((*(float *)(point + 0x30) - MIN_Z) * 64.0f / (MAX_Z - MIN_Z));
        s32 col = (s32)((*(float *)(point + 0x28) - MIN_X) * 64.0f / (MAX_X - MIN_X));
        *(s32 *)(cell + 0x58) = row * 64 + col;
    }
    /*
     * func_00106F34 checks all three slots. For cost 0xFFFF it tries flat offsets -65,
     * -64, -63, -1, +1, +63, +64, +65 in order, with index bounds but no separate
     * column check.
     */
    func_00106F34((RuntimeUnit *)unit);
    {
        u32 route_flags;
        mode_flags = D_801F365D;
        D_801F0DE8[0] = 0;
        D_801F0DE0[0] = 0;
        route_flags = unit->flags;
        /*
         * Set route state +0x6C to 1 and enable route mask 0x02 while releasing the
         * modal bit.
         */
        unit->word_6c = 1;
        D_801F365D = mode_flags & ~1;
        unit->flags = route_flags | 2;
    }
    if (restore) {
        unit->bytes_90[0] = D_80214A61;
        unit->bytes_90[1] = D_80214A62;
        unit->bytes_90[2] = D_80214A63;
    }
    unit->byte_98 = 0;
    D_801F3658 = -1;
    D_801F1074 = -1;
    unit->float_9c = -1.0f;
    /*
     * Pursuit resets +0x84. Avoidance initializes +0x88 to 90, which the anchor case
     * immediately clears.
     */
    if (unit->bytes_90[1] == 1)
        map_unit_init_pursuit_mode(unit);
    else if (unit->bytes_90[1] == 2)
        map_unit_init_avoidance_mode(unit);
    if (unit->flags & MAP_UNIT_FLAG_LEGION_ANCHOR)
        unit->words_7c[3] = 0;
    clear_route_flags(unit);
    D_80210219 = 0x11;
    /*
     * An explicit order can survive commit, but any acquired pursuit and stored
     * destination are discarded.
     */
    unit->words_7c[2] = -1;
    unit->flags &= ~0x800000;
    for (i = 0; i < 8; ++i)
        if (D_801F1039[i] == unit->squad_index)
            break;
    if (i != 8) {
        D_801F1039[i] = -1;
        D_801F1042[i] = 0xFFFF;
        D_801F1052[i] = 0;
    }
}

/* Return value with the requested mask removed. */
static __inline__ u32 clear_flag(u32 value, u32 flag)
{
    return value & ~flag;
}

/*
 * Release path storage, reset the point count and route state, and return to idle. A
 * nonzero copyByte92 restores only +0x92 from the dialog. The separate 0x2000 path
 * still restores +0x91 from +0x98.
 */
void stage_map_clear_selected_unit_route(s32 copyByte92)
{
    MapUnit *unit = g_map_unit_ptrs[D_801F3658];
    u32 previous;
    u32 flags;
    f32 x, y, z;
    s32 word_work;
    /* Preserve the observed 48-byte frame without adding instructions. */
    volatile u8 frame_pad[16];
    u32 first_flags;
    u32 state;
    s32 location;
    f32 negative;
    s32 reset_value;
    u8 savedByte;

    func_00109C04();
    func_001072B8(unit);
    first_flags = (*(u32 *)&unit->flags);
    /* The real intervening byte and predicate phases keep the two sentinel
     * materializations separate in KMC GCC 2.7.2. */
    reset_value = -1;
    (*(s32 *)&unit->words_7c[2]) = reset_value;
    if (first_flags & 0x2000) {
        /* Reuse the later word-copy temporary through the mask constant and
         * its result; separate temporaries change the first register choices. */
        word_work = ~0x2000;
        word_work &= first_flags;
        /* These ordered accesses retain clear-before-byte-copy scheduling. */
        (*(volatile u32 *)&unit->flags) = word_work;
        savedByte = (*(volatile u8 *)&unit->byte_98);
        unit->byte_98 = 0;
        (*(s32 *)&unit->words_7c[2]) = reset_value;
        reset_value = savedByte;
        (*(u8 *)&unit->bytes_90[1]) = (u8)reset_value;
        (*(f32 *)&unit->float_9c) = -1.0f;
    }
    reset_value = copyByte92;
    if (reset_value != 0)
        (*(u8 *)&unit->bytes_90[2]) = D_80214A63;
    state = D_801F365D;
    negative = -1.0f;
    D_801F0DE8[0] = 0;
    D_801F0DE0[0] = 0;
    previous = (*(u32 *)&unit->flags);
    location = unit->location;
    reset_value = -1;
    D_801F3658 = reset_value;
    D_801F1074 = reset_value;
    (*(s32 *)&unit->word_6c) = 0;
    D_801F365D = state & 0xFE;
    /*
     * Clear the route, unit and site flags. The explicit target word itself is left
     * untouched.
     */
    flags = clear_flag(clear_flag(clear_flag(previous, 2), 4), 0x200);
    unit->field_20 = 0;
    (*(u8 *)&unit->byte_98) = 0;
    unit->float_9c = negative;
    (*(u32 *)&unit->flags) = flags;
    /*
     * At a site with +0x92 clear, store the current position and cell as a destination.
     * Legion members also require +0x91 clear.
     */
    if (location != reset_value && (*(u8 *)&unit->bytes_90[2]) == 0 &&
        (!(previous & 0x40) || (*(u8 *)&unit->bytes_90[1]) == 0)) {
        /* Keep the three float reads before the word read. With ordinary
         * reads GCC hoists the reused word temporary ahead of them. */
        x = (*(volatile f32 *)&unit->pos[0]);
        y = (*(volatile f32 *)&unit->pos[1]);
        z = (*(volatile f32 *)&unit->pos[2]);
        word_work = (*(volatile s32 *)&unit->map_cell);
        (*(u32 *)&unit->flags) = flags | 0x800000;
        unit->dest_pos[0] = x;
        unit->dest_pos[1] = y;
        unit->dest_pos[2] = z;
        unit->home_tile = word_work;
    }
    D_80210219 = 0x11;
}

/* === Deferred editor replies and list targets === */
/*
 * Consume the primary editor state in place. Reply 1 commits pending state 1 or clears
 * state 2 with restoration enabled. Reply 2 resumes editing. Other responses leave the
 * request pending.
 */
static void func_0011DA44(s32 *state)
{
    s32 restore = 0;

    if (*state == 1) {
        if (D_80214A60 == 1) {
            stage_map_commit_selected_unit_route(1);
            *state = 0;
        } else if (D_80214A60 == 2) {
            D_801F0DE0[0] = 1;
            D_801F365D &= ~1;
            *state = 0;
            restore = 1;
        }
    } else if (*state == 2) {
        if (D_80214A60 == 1) {
            stage_map_clear_selected_unit_route(1);
            *state = 0;
        } else if (D_80214A60 == 2) {
            D_801F0DE0[0] = 1;
            D_801F365D &= ~1;
            *state = 0;
            restore = 1;
        }
    }

    /*
     * Only a return to editing with a saved cell set restores the three cached indices.
     */
    if (restore && D_801EACC4) {
        D_801EACC4 = 0;
        D_801F36C4[0] = D_801F0B10;
        D_801F36C8 = D_801F0B14;
        D_801F36CC = D_801F0B18;
    }
}

/*
 * The selection word is shared by map handlers. A type 2 list entry uses the low seven
 * bits to look up the first squad of the legion.
 */
#define MAP_SELECTED_SLOT_ADDRESS ((s32 *)0x801F0E00u)
#define UNIT_ID(arg) D_801969BA[(arg) & 0x7F][0]
#define SELECT_UNIT(id) g_map_unit_ptrs[map_unit_index_below_limit_or_minus_one(id)]
#define PROJECT(scale) { \
    row = z; \
    column = x; \
    row -= D_801F0D98.min_z; \
    row *= scale; \
    row /= D_801F0D98.max_z - D_801F0D98.min_z; \
    column -= D_801F0D98.min_x; \
    column *= scale; \
    column /= D_801F0D98.max_x - D_801F0D98.min_x; \
}
#define CELL_INDEX(bits) (((u32)(s32)row << (bits)) + (s32)column)
#define POSITION_CAMERA(unit) stage_map_begin_camera_action((unit)->pos[0], (unit)->pos[1], (unit)->pos[2], D_8018F58C, 25)

/*
 * Wait for a list result, then clear *pending and resolve a unit, site or legion lead.
 * A rejected append can still move the camera. Cancel releases the modal bit and leaves
 * a full route in confirmation mode.
 */
void stage_map_apply_route_list_selection(s32 *pending)
{
    MapUnit *unit, *other;
    u8 *request;
    float position[3];
    float x, y, z, row, column;
    u8 *indices;
    u32 first, second;
    u8 **layers, *primary, *alternate, *cell, *unit_cell;
    u32 point_offset;
    s32 slot;
    u8 id;
    int terrain;

    request = D_80213780;
    if (!request[0])
        return;
    D_801F0DE0[0] = 1;
    D_801F0DE8[0] = 1;
    *pending = 0;
    switch (D_80213781) {
    case 0:
        slot = map_unit_index_below_limit_or_minus_one(D_80213782);
        unit = g_map_unit_ptrs[slot];
        D_801F0E00.slot = slot;
        x = unit->pos[0];
        y = unit->pos[1];
        z = unit->pos[2];
        break;
    case 1:
        func_0012EA80(D_80213782, position);
        x = position[0];
        y = position[1];
        z = position[2];
        /* Use -1 to distinguish a direct site selection from a resolved unit slot. */
        D_801F0E00.slot = -1;
        break;
    case 2:
        slot = map_unit_index_below_limit_or_minus_one(UNIT_ID(D_80213782));
        unit = g_map_unit_ptrs[slot];
        D_801F0E00.slot = slot;
        x = unit->pos[0];
        y = unit->pos[1];
        z = unit->pos[2];
        break;
    default:
        D_801F365D &= ~1;
        if (g_map_unit_ptrs[D_801F3658]->field_20 == 3)
            D_801F0DE8[0] = 3;
        return;
    }
    unit = g_map_unit_ptrs[D_801F3658];
    /*
     * List entries require a passable cell, room among the three points and no final
     * explicit unit target. The cursor's exception for a -1 cell does not apply here.
     */
    if (stage_map_check_cell_passable(x, z, D_801F3658) >= 0 && unit->field_20 < 3 &&
        (unit->flags & 0x204) != 4) {
        PROJECT(64.0f);
        indices = D_800E7AC2;
        first = *indices;
        second = D_800E7AC3;
        indices = (u8 *)((u32)indices - 0x32);
        layers = (u8 **)indices;
        primary = layers[first];
        alternate = layers[second];
        /*
         * Save the coarse cell before projecting again at fine resolution for terrain
         * tags.
         */
        D_801F36C4[unit->field_20] = CELL_INDEX(6);
        point_offset = unit->field_20 * 12;
        *(float *)((u32)unit + point_offset + 0x28) = x;
        point_offset = unit->field_20 * 12;
        *(float *)((u32)unit + point_offset + 0x2C) = y;
        point_offset = unit->field_20 * 12;
        *(float *)((u32)unit + point_offset + 0x30) = z;
        /*
         * Start with the resolved slot in D_801F0E00. The same local becomes a terrain
         * or target tag.
         */
        terrain = *MAP_SELECTED_SLOT_ADDRESS;
        if (terrain >= 0) {
            int use_location_flag = 0;
            MapUnit *selected_unit;
            other = g_map_unit_ptrs[terrain];
            if (!(other->flags & 8)) {
                int use_location = 0;
                selected_unit = other;
                /*
                 * Only a nonplayer chosen in mode 1 becomes an explicit unit order via
                 * this list.
                 */
                if (D_801F105E[0] == 1) {
                    unit->flags = (unit->flags | 4) & ~0x200;
                    terrain += 0x40;
                    unit->words_7c[1] = D_801F0E00.slot;
                } else {
                    float column, row;
                    PROJECT(256.0f);
                    cell = primary + CELL_INDEX(8);
                    terrain = func_801DD280(*cell) ? alternate[D_801F36C4[unit->field_20]] : *cell;
                    /*
                     * In other modes an occupied site overrides the tile. Mode 0
                     * encodes the site ID, while the other case uses 15.
                     */
                    if (selected_unit->location != -1) {
                        terrain = 15;
                        if (!D_801F105E[0]) {
                            terrain = selected_unit->location - 0x80;
                            use_location = 1;
                        }
                    }
                    if (use_location)
                        unit->flags = (unit->flags & ~4) | 0x200;
                }
                unit->bytes_bb[2 + (unit->field_20)] = terrain;
            } else {
                float column, row;
                selected_unit = other;
                /*
                 * Player selections always start with a terrain lookup. Clear old
                 * target flags before optionally restoring site mode.
                 */
                PROJECT(256.0f);
                unit_cell = primary + CELL_INDEX(8);
                unit->bytes_bb[2 + (unit->field_20)] = func_801DD280(*unit_cell)
                    ? alternate[D_801F36C4[unit->field_20]] : *unit_cell;
                if (selected_unit->location != -1) {
                    terrain = 15;
                    if (!D_801F105E[0]) {
                        terrain = selected_unit->location - 0x80;
                        use_location_flag = 1;
                    }
                    unit->bytes_bb[2 + (unit->field_20)] = terrain;
                }
                unit->flags &= ~4;
                unit->flags &= ~0x200;
                if (use_location_flag)
                    unit->flags |= 0x200;
            }
        } else {
            /*
             * A direct site sets flag 0x200 even when the stored tag is 15 instead of
             * an encoded site.
             */
            terrain = 15;
            if (!D_801F105E[0])
                terrain = request[2] - 0x80;
            unit->bytes_bb[2 + (unit->field_20)] = terrain;
            unit->flags = (unit->flags & ~4) | 0x200;
        }
        unit->field_20++;
        D_801F0DE0[0] = 1;
        D_801F0DE8[0] = 1;
        D_801F3600 = 1;
        D_801F365D &= ~1;
    } else {
        D_801F0DE0[0] = 1;
        D_801F0DE8[0] = 3;
        D_801F365D &= ~1;
    }
    /*
     * Action 25 focuses the choice after either append or rejection and returns to the
     * editor.
     */
    switch (request[1]) {
    case 0:
        id = request[2];
        unit = SELECT_UNIT(id);
        POSITION_CAMERA(unit);
        break;
    case 1:
        func_0012EA80(request[2], position);
        stage_map_begin_camera_action(position[0], position[1], position[2], D_8018F58C, 25);
        break;
    case 2:
        id = UNIT_ID(request[2]);
        unit = SELECT_UNIT(id);
        POSITION_CAMERA(unit);
        break;
    }
}

/* === Leaving the map and preparing a clash === */
/*
 * Prepare the map for a scene change. Normalize deployment state, release transient
 * lists, snapshot the unit bank, map, scan bound and camera, then clear the live
 * copies. Set D_80186FF0 to 1 and clear flag 0x24.
 */
void stage_map_save_and_clear_runtime_state(void)
{
    s32 i;
    func_00019e10();
    for (i = 0; i < g_map_unit_active_count; i++) {
        MapUnit *unit = g_map_unit_ptrs[i];
        /*
         * Units without WAKEABLE lose ACTIVE. For active, wakeable players missing bit
         * 0x20, also drop opposing pursuit and timed references and clear deployment
         * records.
         */
        if (!(unit->flags & 0x10)) {
            unit->flags &= ~1;
            func_001072B8(unit);
        } else if ((unit->flags & 0x39) == 0x19) {
            map_unit_clear_opposing_pursuit_and_event_slot((void *)unit);
            unit->flags &= ~1;
            unit->flags |= 0x20;
            map_unit_clear_squad_deployed_flag(unit);
            unit->flags &= ~0x200000;
            if (unit->flags & MAP_UNIT_FLAG_LEGION_ANCHOR)
                D_801969B9[func_0012E968(unit)][0] &= ~4;
        } else {
            func_001072B8(unit);
        }
        /* Remove the nearby list at +0xA8 before copying the unit bank. */
        if (unit->runtime_a0[2]) {
            resource_free((void *)unit->runtime_a0[2]);
            unit->runtime_a0[2] = 0;
        }
        if (unit->flags & 0x04000000)
            unit->flags &= ~0x04000000;
    }
    if (D_801F0BB0[0]) {
        resource_free(D_801F0BB0[0]);
        D_801F0BB0[0] = 0;
    }
    /* D_801951C8 addresses the allocation field at +0x18 of each 0x24 byte site row. */
    for (i = 0; i < D_801F1070; i++) {
        if (D_801951C8[i].allocation) {
            resource_free(D_801951C8[i].allocation);
            D_801951C8[i].allocation = 0;
        }
    }
    func_001495D4();
    memset_00023780(&D_801910F0, sizeof(D_801910F0));
    memset_00023780(&D_801936E8, sizeof(D_801936E8));
    memset_00023780(&D_801951A8, sizeof(D_801951A8));
    memset_00023780(&D_80193B60, sizeof(D_80193B60));
    /*
     * Save 0x2580 bytes for all 50 units, 0x2E0 for map state and 0x58 for the camera.
     * The active scan bound is a separate word.
     */
    D_801910F0 = g_map_unit_pool;
    D_801936E8 = D_801F0D90;
    D_801951A8 = g_map_unit_active_count;
    D_80193B60 = *D_8018F58C;
    memset_00023780(&g_map_unit_pool, sizeof(g_map_unit_pool));
    memset_00023780(&D_801F0D90, sizeof(D_801F0D90));
    memset_00023780(&g_map_unit_active_count, sizeof(g_map_unit_active_count));
    memset_00023780(D_8018F58C, sizeof(*D_8018F58C));
    D_80186FF0 = 1;
    func_0005c090(0x24, 0);
}

/*
 * Poll the clash introduction in state 0x11. Rebuild the descriptor on every call.
 * Return 0 while waiting, 1 on ordinary completion or 3 when story request 8 succeeds.
 * The map loop carries the nonzero result into state 0x13.
 */
s32 stage_map_update_clash_dialog(void)
{
    MapUnit *unit;
    u8 *state = &D_801F0E10;
    void *first, *second, *third;
    s32 result;
    stage_prepare_battle_clash(D_801F0E00.slot, D_801F0E04);
    unit = g_map_unit_ptrs[D_801F0E00.slot];
    /* A missing dialog ID is a diagnostic stop here. */
    if (D_801F36D0 == -1) {
        func_00023940(D_801EE460);
        for (;;) {
        }
    }
    first = D_8018F500;
    second = D_8018F504;
    third = D_8018F508;
    /*
     * Special camera action 0x2E in mode 2 with a ready first member waits for text
     * channel zero. Other 0x2E cases use the message dialog below.
     */
    if (D_801F0CA4 == 0x2E && D_800E9C16 == 2 && func_0012DA10(unit) && !func_0012DA9C(unit)) {
        result = 0;
        if (func_000ec9ec(0) & 1) {
            result = 1;
            *state = 0;
            if (func_0004813c(8)) {
                D_80186FF0 = 1;
                D_801F0DE0[0] = 0;
                D_801F365D &= ~1;
                result = 3;
            }
        }
    } else if (func_801DD2B0(unit) || D_801F0CA4 == 0x2E || !func_0012DA10(unit) ||
               func_0012DA9C(unit)) {
        u8 choice;
        choice = stage_map_update_message_dialog(D_801F36D0, first, second, third, 2, -1);
        result = 0;
        /*
         * Both completed message responses advance the clash. The value 3 returned by
         * this handler depends on the subsequent story check.
         */
        if ((choice == 1) | (choice == 3)) {
            *state = 0;
            result = 1;
            if (func_0004813c(8)) {
                D_80186FF0 = 1;
                D_801F0DE0[0] = 0;
                *state = 0;
                D_801F365D &= ~1;
                result = 3;
            }
        }
    } else {
        result = 0;
        /*
         * The remaining path updates the loaded overlay before polling the same
         * channel.
         */
        func_80214F80();
        if (func_000ec9ec(0) & 1) {
            result = 1;
            *state = 0;
            if (func_0004813c(8)) {
                D_80186FF0 = 1;
                D_801F0DE0[0] = 0;
                *state = 0;
                D_801F365D &= ~1;
                result = 3;
            }
        }
    }
    return result;
}

/* === Command dialog actions === */
#define DIALOG_FIELDS(unit) ((UnitDialogFields *)(unit))
#define FLAGS(u) ((u)->flags)
#define LINKS(u) ((u)->word_78)
/* Both expressions address the selection word eight bytes after the command.
 * Keeping the two offsets distinct lets KMC share the command's base register. */
#define INITIAL_SELECTION(state) (((DialogStateWord *)(~(~(u32)(state) - 1U) + 7U))->value)
#define REOPENED_SELECTION(state) (((DialogStateWord *)(-(-(u32)(state) - 8U)))->value)
#define CLOSE_DIALOG() \
    { \
        *dialog_active = 0; \
        D_801F36D0 = -1; \
        D_801F3680 = -1; \
    }
#define DIALOG_FINISHED ((response == 1) | (response == 3))
#define MENU_UNIT() g_map_unit_ptrs[D_801F3658]
/*
 * Recompute the unit menu mode here. Each action restores its own page and cursor
 * afterwards.
 */
#define RESTORE_MENU() \
    { \
        MapUnit *selected; \
        *dialog_active = 0; \
        D_801F0DE0[0] = 4; \
        selected = MENU_UNIT(); \
        D_801F36D0 = -1; \
        D_801F3680 = -1; \
        D_801F0FE1[0] = map_unit_get_command_menu_mode(selected); \
    }
#define FOLLOW_MEMBER() \
    { \
        if (FLAGS(unit) & 0x40) { \
            D_801F3658 = D_801F1074; \
            unit = units[D_801F1074]; \
            D_801F1074 = -1; \
        } \
    }
/*
 * A pending encounter uses +0x7C as the opposite unit index. Release both ends
 * together.
 */
#define CLEAR_UNIT_LINK(u) \
    { \
        if (LINKS(u) & 16) { \
            LINKS(units[(s32)(u)->words_7c[0]]) &= ~16; \
            LINKS(u) &= ~16; \
        } \
    }

/*
 * Poll state 9 and dispatch the signed action in D_801F3680. The dialog ID chooses the
 * panel. Response 2 waits, 1 confirms and 3 cancels. A confirmed choice panel records
 * the selected option separately in D_8019EE40. This handler always returns zero and
 * communicates transitions through map state.
 */
s32 stage_map_handle_command_dialog_response(void)
{
    void *dialog_arg0 = D_8018F500, *dialog_arg1 = D_8018F504;
    s32 dialog_id = D_801F36D0;
    void *dialog_arg2 = D_8018F508;
    s8 *dialog_active = &D_801F0E11;
    u8 response;
    s32 menu_choice;
    MapUnit *unit, **units;

    float position[8];

    /*
     * Only these IDs open the second panel for choices. Both panel types share the
     * three arguments.
     */
    switch (dialog_id) {
    case 0x1d:
    case 0x1e:
    case 0x23:
    case 0x2f:
    case 0x35:
    case 0x7c:
    case 0x7d:
    case 0x80:
        response = stage_map_update_choice_dialog(D_801F36D0, dialog_arg0, dialog_arg1, dialog_arg2, 0, D_801F3674, -1);
        break;
    default:
        response = stage_map_update_message_dialog(D_801F36D0, dialog_arg0, dialog_arg1, dialog_arg2, D_801F3674, -1);
        break;
    }
    if (D_801F3680 < 0) {
        /*
         * Action -4 clears unit flag 0x20 for the selected squad or legion only on
         * confirmation of option zero.
         */
        if (D_801F3680 == -4) {
            if (response == 1) {
                if (D_8019EE40 == 0) {
                    D_801F0DE0[0] = 0;
                    D_801F0DE8[0] = 0;
                    *dialog_active = 0;
                    unit = g_map_unit_ptrs[D_801F0E00.slot];
                    units = g_map_unit_ptrs;
                    D_801F36D0 = -1;
                    D_801F3680 = -1;
                    D_801F365D &= ~1;
                    if (!(FLAGS(unit) & 0x40))
                        FLAGS(unit) &= ~0x20;
                    else {
                        s32 group = func_0012E968(unit);
                        s32 slot;
                        u8 *entries = D_801969BA[group];
                        /*
                         * Legion rows have five squad slots. Skip the 0xFF holes before
                         * converting to unit indices.
                         */
                        for (slot = 0; slot < 5; slot++) {
                            s32 entry = entries[slot];
                            if (entry != 255)
                                FLAGS(g_map_unit_ptrs[map_unit_index_below_limit_or_minus_one(entry)]) &= ~0x20;
                        }
                    }
                } else if (D_8019EE40 == 1) {
                    D_801F36D0 = -1;
                    D_801F0DE0[0] = 0;
                    D_801F0DE8[0] = 0;
                    D_801F3680 = -1;
                    *dialog_active = 0;
                    D_801F365D &= ~1;
                }
            } else if (response == 3) {
                D_801F36D0 = -1;
                D_801F0DE0[0] = 0;
                D_801F0DE8[0] = 0;
                D_801F3680 = -1;
                *dialog_active = 0;
                D_801F365D &= ~1;
            }
        } else if (DIALOG_FINISHED) {
            s32 *state = &D_801F0DE0[0];
            *dialog_active = 0;
            D_801F3680 = -1;
            ((DialogStateWord *)state)->value = 0;
            D_801F3658 = -1;
            INITIAL_SELECTION(state) = 0;
            D_801F365D &= ~1;
            /*
             * Dialog 0x33 releases the active request. IDs 8 and 9 reopen the main menu
             * after deployment list failures.
             */
            if (D_801F36D0 == 0x33)
                D_801F0DFC = 0;
            if ((u16)(D_801F36D0 - 8) < 2U) {
                state[0] = 3;
                REOPENED_SELECTION(state) = 0;
                D_801F365D |= 1;
                D_801F0FE0 = 0;
            }
            D_801F36D0 = -1;
        }
    } else {
        switch (D_801F3680) {
        case 1:
            /*
             * Consume the arrival request on either completion. Only confirmed option
             * zero focuses the unit via camera action 1.
             */
            if (DIALOG_FINISHED) {
                MapUnit *unit;
                unit = g_map_unit_ptrs[D_801F0E00.slot];
                *dialog_active = 0;
                D_801F0DE0[0] = 0;
                D_801F0DE8[0] = 0;
                D_801F36D0 = -1;
                D_801F3680 = -1;
                LINKS(unit) &= ~1;
                ((DialogStateWord *)&D_801F0DFC)->value = 0;
                if (response == 1 && D_8019EE40 == 0) {
                    D_801F3658 = D_801F0E00.slot;
                    stage_map_begin_camera_action(unit->pos[0], unit->pos[1], unit->pos[2], D_8018F58C, 1);
                } else if (response == 3 || (response == 1 && D_8019EE40 == 1))
                    D_801F365D &= ~1;
                /*
                 * Mask 0x00FFFF00 tests bytes +0x91 and +0x92 together. At a site with
                 * both clear, save the current destination regardless of the focus
                 * choice.
                 */
                if (unit->location != -1 && !(DIALOG_FIELDS(unit)->state_bits & 0xFFFF00)) {
                    FLAGS(unit) |= 0x800000;
                    unit->dest_pos[0] = unit->pos[0];
                    unit->dest_pos[1] = unit->pos[1];
                    unit->dest_pos[2] = unit->pos[2];
                    unit->home_tile = unit->map_cell;
                }
            }
            break;
        case 2:
            /*
             * Confirm deployment with option zero. Site -1 supplies HQ and camera
             * action 0x15 places the selected squad and any followers there. Other
             * completed replies reopen the list.
             */
            if (DIALOG_FINISHED) {
                CLOSE_DIALOG();
                if (response == 1 && D_8019EE40 == 0) {
                    func_0012EA80(-1, position);
                    stage_map_begin_camera_action(position[0], position[1], position[2], D_8018F58C, 0x15);
                } else
                    stage_map_open_deployment_list();
            }
            break;
        case 3:
            /*
             * Actions 3 and 4 commit or clear on response 1. Response 3 returns to
             * editing without applying either change.
             */
            if (response == 1) {
                CLOSE_DIALOG();
                stage_map_commit_selected_unit_route(0);
            } else if (response == 3) {
                CLOSE_DIALOG();
                D_801F0DE0[0] = 1;
                D_801F365D &= ~1;
            }
            break;
        case 4:
            if (response == 1) {
                CLOSE_DIALOG();
                stage_map_clear_selected_unit_route(0);
            } else if (response == 3) {
                CLOSE_DIALOG();
                D_801F0DE0[0] = 1;
                D_801F365D &= ~1;
            }
            break;
        case 5:
            if (DIALOG_FINISHED) {
                /*
                 * Either completion clears the selected unit's 0x20 bit and releases
                 * the selection.
                 */
                unit = MENU_UNIT();
                func_0015DF10(0x17c);
                {
                    u32 clear_selection_mask = ~0x20U;
                    u32 unit_flags = unit->flags;
                    clear_selection_mask &= unit_flags;
                    *(u32 *)unit = clear_selection_mask;
                }
                CLOSE_DIALOG();
                D_801F0DE0[0] = 0;
                D_801F0DE8[0] = 0;
                D_801F3658 = -1;
                D_801F365D &= ~1;
            }
            break;
        case 7:
            if (DIALOG_FINISHED) {
                MapUnit *unit;
                MapUnit **units;
                /*
                 * For action 7, confirmed option zero cancels paired encounters, resets
                 * routes and clears 0x20 for the solo squad or each occupied legion
                 * slot.
                 */
                if (response == 1 && D_8019EE40 == 0) {
                    func_0015DF10(0x17c);
                    D_801F0DE0[0] = 0;
                    D_801F0DE8[0] = 0;
                    unit = MENU_UNIT();
                    units = g_map_unit_ptrs;
                    D_801F365D &= ~1;
                    if (!(FLAGS(unit) & 0x40)) {
                        CLEAR_UNIT_LINK(unit);
                        func_0010746C(unit);
                        FLAGS(unit) &= ~0x20;
                    } else {
                        s32 group = func_0012E968(unit);
                        s32 slot_index;
                        for (slot_index = 0; slot_index < 5; slot_index++) {
                            s32 member_index = g_legion_records[group].squads[slot_index];
                            if (member_index != 255) {
                                MapUnit **slot = &g_map_unit_ptrs[member_index];
                                if (LINKS(*slot) & 16) {
                                    LINKS(g_map_unit_ptrs[(s32)(*slot)->words_7c[0]]) &= ~16;
                                    LINKS(*slot) &= ~16;
                                }
                                func_0010746C(*slot);
                                FLAGS(*slot) &= ~0x20;
                            }
                        }
                    }
                    D_801F3658 = -1;
                } else {
                    units = g_map_unit_ptrs;
                    unit = MENU_UNIT();
                    /*
                     * Otherwise reopen page 1. Start at cursor 3 for a solo unit or 2
                     * for a legion, adding one for a populated route on the unit or
                     * lead.
                     */
                    D_801F0DE0[0] = 4;
                    D_801F0FE1[0] = map_unit_get_command_menu_mode(unit);
                    if (!(FLAGS(unit) & 0x40)) {
                        if (FLAGS(unit) & 2) {
                            if (unit->field_20)
                                D_801F0FE0 = 4;
                            else
                                D_801F0FE0 = 3;
                        } else
                            D_801F0FE0 = 3;
                    } else {
                        unit = units[D_801969BA[func_0012E968(unit)][0]];
                        if (FLAGS(unit) & 2) {
                            if (unit->field_20)
                                D_801F0FE0 = 3;
                            else
                                D_801F0FE0 = 2;
                        } else
                            D_801F0FE0 = 2;
                    }
                    D_801F0FDF[0] = 1;
                }
            }
            break;
        /*
         * Actions 8 through 12 restore the unit menu. Page is D_801F0FDF and cursor is
         * D_801F0FE0. Actions 9 and 10 can restore a saved legion member via
         * D_801F1074.
         */
        case 8:
            if (DIALOG_FINISHED) {
                RESTORE_MENU();
                D_801F0FDF[0] = 0;
                ((MenuChoice *)&D_801F0FE0)->value = 2;
                if ((MENU_UNIT()->flags) & 0x40)
                    D_801F0FE0 = 3;
            }
            break;
        case 9:
            if (DIALOG_FINISHED) {
                MapUnit *unit;
                MapUnit **units;
                unit = MENU_UNIT();
                units = g_map_unit_ptrs;
                *dialog_active = 0;
                D_801F0DE0[0] = 4;
                D_801F36D0 = -1;
                D_801F3680 = -1;
                FOLLOW_MEMBER();
                D_801F0FE1[0] = map_unit_get_command_menu_mode(unit);
                D_801F0FDF[0] = 1;
            }
            break;
        case 10:
            if (DIALOG_FINISHED) {
                MapUnit *unit;
                MapUnit **units;
                unit = MENU_UNIT();
                units = g_map_unit_ptrs;
                *dialog_active = 0;
                D_801F0DE0[0] = 4;
                D_801F3680 = -1;
                FOLLOW_MEMBER();
                D_801F0FE1[0] = map_unit_get_command_menu_mode(unit);
                /*
                 * Read the dialog ID before clearing it. Only 0x78 selects cursor 1
                 * here.
                 */
                if (D_801F36D0 == 0x78)
                    D_801F0FE0 = 1;
                else
                    D_801F0FE0 = 0;
                D_801F36D0 = -1;
                D_801F0FDF[0] = 1;
            }
            break;
        case 11:
            if (DIALOG_FINISHED) {
                RESTORE_MENU();
                D_801F0FDF[0] = 0;
                ((MenuChoice *)&D_801F0FE0)->value = 1;
                if ((MENU_UNIT()->flags) & 0x40) {
                    menu_choice = 2;
                    goto save_menu_choice;
                }
            }
            break;
        case 12:
            if (DIALOG_FINISHED) {
                RESTORE_MENU();
                D_801F0FDF[0] = 3;
                D_801F0FE0 = 0;
            }
            break;
        case 13:
            if (DIALOG_FINISHED) {
                *dialog_active = 0;
                D_801F3658 = -1;
                D_801F365D &= ~1;
                /*
                 * Confirmed option zero sets flag 0x21, combines the transition result
                 * with 0x400 and enters state 0x63. This path does not run the mission
                 * outcome predicates.
                 */
                if (response == 1 && D_8019EE40 == 0) {
                    func_0005c090(0x21, 1);
                    {
                        u16 map_id = D_801AB850->map_id;
                        D_801E7D62 = 0x400;
                        D_801E7D62 |= func_000f7e5c(map_id, 15);
                    }
                    D_801F0DE0[0] = 99;
                } else {
                    D_801F0DE0[0] = 3;
                    D_801F3658 = -1;
                    D_801F0DE8[0] = 0;
                    /*
                     * Rebuild the main menu cursor around its stage list and the
                     * conditional 0x29 entry.
                     */
                    D_801F0FE0 = 5;
                    D_801F365D |= 1;
                    if (func_0005c110(0x11))
                        D_801F0FE0 = 4;
                    if (func_00131660())
                        D_801F0FE0++;
                }
            }
            break;
        case 14:
            if (DIALOG_FINISHED) {
                /*
                 * Action 14 reads the saved argument byte at D_801F0E07 on either
                 * completion. A free slot gets 300 ticks, or 600 for a nonzero high
                 * nibble. Clear path, movement modes and target data even if no slot
                 * was claimed.
                 */
                unit = g_map_unit_ptrs[D_801F0E00.slot];
                D_801F3658 = -1;
                *dialog_active = 0;
                D_801F365D &= ~1;
                func_0013A3D8((struct Q7Unit *)unit, D_801F0E07);
                D_801F0DE0[0] = 0;
                func_001072B8(unit);
                unit->bytes_90[0] = 0;
                unit->bytes_90[2] = 0;
                unit->bytes_90[1] = 0;
                unit->words_7c[2] = -1;
                unit->words_7c[1] = -1;
                FLAGS(unit) &= ~0x800000;
            }
            break;
        case 15:
            if (DIALOG_FINISHED) {
                RESTORE_MENU();
                D_801F0FDF[0] = 1;
                D_801F0FE0 = 2;
            }
            break;
        save_menu_choice:
            D_801F0FE0 = menu_choice;
            break;
        case 100:
            break;
        }
    }
    D_80210219 = 0x11;
    return 0;
}

/* === Route editor input === */
/* KMC folds base + 1 into a separate absolute store. Subtracting the byte
 * offset from the unsigned negative address keeps the pair in one base register. */
#define SECOND_STATE(pair) (*(s8 *)(-(-(u32)(pair) - 1U)))

/*
 * Update the selected unit's draft route in state 1. Finish pending replies before new
 * input. Substate 1 allows a new point, 2 signals rejection and 3 handles confirmation.
 * Input 1 backs out, 0 selects, 10 or 2 opens a list, 11 cycles target mode and 15
 * toggles the HUD.
 */
void stage_map_update_route_editor(void)
{
    s32 primary_state, secondary_state;
    States *states = D_801F0E12;
    s32 hit, target, selection_code, count;

    MapUnit *unit;
    void *record;
    primary_state = states->primary;
    secondary_state = states->secondary;
    /*
     * The primary reply wins if both signed bytes are set. Preserve the other byte
     * across the handler.
     */
    if (primary_state) {
        func_0011DA44(&primary_state);
        states->primary = primary_state;
        SECOND_STATE(states) = secondary_state;
        return;
    }
    if (secondary_state) {
        stage_map_apply_route_list_selection(&secondary_state);
        states->primary = primary_state;
        SECOND_STATE(states) = secondary_state;
        return;
    }
    /*
     * stage_map_check_cell_passable excludes the map edges, cost 0xFFFF and tiles 2, 10
     * and 0x17. Type 1 uses cost row 2 and skips region checks. With a region map,
     * other types get -2 from region 10 onward on 0x27 and 0x33, or 19 onward on 0x2F,
     * 0x30, 0x3C and 0x3D.
     */
    hit = stage_map_check_cell_passable(D_801F0DC8, D_801F0DD0, D_801F3658);
    if (hit >= 0) {
        D_801F0DE8[0] = 1;
    } else if (D_801F105E[0] == 1 && ((**D_801F0BB0 != -1) & (hit == -1))) {
        /*
         * Mode 1 can accept -1 with a unit under the cursor. This exception excludes
         * -2.
         */
        D_801F0DE8[0] = D_801F105E[0];
    } else {
        D_801F0DE8[0] = 2;
    }
    /*
     * Project the last occupied waypoint. Mode 1 accepts screen distance up to 25. The
     * helper exits early for an empty set and replaces 99 with the selected index on
     * success, although this caller still tests 99.
     */
    target = func_00108AA0(D_801AB850->field_08, D_801AB850->field_0C, 1);
    if ((target != -1) & (target != 99)) {
        D_801F0DE8[0] = 3;
    } else if (target == 99 && D_801F105E[0] == 1) {
        D_801F0DE8[0] = 1;
    } else if (D_801F36CC != -1 || ((*(u32 *)&g_map_unit_ptrs[D_801F3658]->flags) & 0x204) == 4) {
        /*
         * A full third cell or a unit target without site mode also forces
         * confirmation.
         */
        D_801F0DE8[0] = 3;
    }

    unit = g_map_unit_ptrs[D_801F3658];
    if (*D_800C4BDC & D_801F0CA0[1]) {
        if (unit->field_20) {
            /*
             * D_801F36C0 is one word before the first cached cell. Indexing by the old
             * count removes the last point.
             */
            if ((unit->flags & 0x204) == 4) unit->flags &= ~4;
            unit->flags &= ~0x200;
            D_801F36C0[unit->field_20] = -1;
            --unit->field_20;
            if (*D_801F0DE8 == 3) *D_801F0DE8 = 1;
        } else {
            D_801F36C4[0] = D_801F36C8 = D_801F36CC = -1;
            D_801F365D |= 1;
            /*
             * Restore the saved unit snapshot while preserving the current nearby list.
             * For a legion, switch back to the saved member before moving the camera.
             */
            func_00105C78((Unit105 *)unit);
            if (unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) {
                unit = g_map_unit_ptrs[D_801F1074];
                D_801F3658 = D_801F1074;
                D_801F1074 = -1;
            }
            D_801F0DE8[0] = 0;
            stage_map_begin_camera_action(unit->pos[0], unit->pos[1], (*(f32 *)&unit->pos[2]), D_8018F58C, 0);
        }
        func_0015DF10(1);
    } else if (*D_800C4BDC & D_801F0CA0[0]) {
        if (D_801F0DE8[0] == 3) {
            unit->target_angle = unit->angle;
            func_0015DF10(6);
            if (target != 99) {
                D_801F365D |= 1;
                /*
                 * Flag 31 plus held input 11 copies the final waypoint straight into
                 * position. Recompute the cell, commit, then reset the route and
                 * discard pending arrival.
                 */
                if (func_0005c110(31) && (*D_800E8108 & D_801F0CA0[11])) {
                    unit->pos[0] = UNIT_WAYPOINTS(unit)[unit->field_20 - 1].x;
                    unit->pos[1] = UNIT_WAYPOINTS(unit)[unit->field_20 - 1].y;
                    (*(f32 *)&unit->pos[2]) = UNIT_WAYPOINTS(unit)[unit->field_20 - 1].z;
                    unit->map_cell = ((s32)(((*(f32 *)&unit->pos[2]) - D_801F0D9C[0]) * 64.0f / (D_801F0DA4 - D_801F0D9C[0])) << 6)
                                         + (s32)((unit->pos[0] - D_801F0D98.min_x) * 64.0f / (D_801F0DA0 - D_801F0D98.min_x));
                    stage_map_commit_selected_unit_route(0);
                    func_0010746C(unit);
                    unit->flags &= ~0x800000;
                    unit->word_78 &= ~1;
                } else if (!(unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER)) {
                    stage_map_commit_selected_unit_route(0);
                    unit->word_78 &= ~1;
                    return;
                } else {
                    /*
                     * Legion confirmation saves the selected slot and row before commit
                     * clears the selection.
                     */
                    unit->bytes_b4[1] = 255;
                    D_801F365D |= 1;
                    D_801F0E00.slot = D_801F3658;
                    D_801F0E04 = func_0012E968(unit);
                    stage_map_commit_selected_unit_route(0);
                    unit->word_78 &= ~1;
                }
            } else if (!(unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER)) {
                /*
                 * The 99 branch checks a solo unit for a timed region action. Dialog
                 * paths store selection_code while immediate registration reads the low
                 * byte at +0x7C.
                 */
                selection_code = (u8)func_801E5730(unit);
                if (selection_code) {
                    if (D_800E9C16 == 2) {
                        D_801F0DE0[0] = 45;
                        D_801F0DE8[0] = 0;
                        D_801F36D0 = 366;
                        D_8018F500 = map_unit_get_squad_leader_or_first_member(unit);
                        D_801F3680 = 14;
                        D_801F365D |= 1;
                        D_801F0E00.slot = unit->squad_index;
                        D_801F0E04 = selection_code;
                        stage_map_clear_all_unit_paths();
                        func_000ec838(0, (u16)((u16)D_801F36D0 + func_801DCF90(unit)), 160, 120, 160, 50,
                                     D_80193BD1[D_801971F2[unit->squad_index * 25] * 56], 0, 0);
                    } else if (D_800E9C16 == 1) {
                        D_801F0DE0[0] = 9;
                        D_801F0DE8[0] = 0;
                        D_801F36D0 = 44;
                        D_8018F500 = map_unit_get_squad_leader_or_first_member(unit);
                        D_801F3680 = 14;
                        D_801F3674 = 2;
                        D_801F365D |= 1;
                        D_801F0E00.slot = unit->squad_index;
                        D_801F0E04 = selection_code;
                    } else {
                        func_0013A3D8((struct Q7Unit *)unit, ((u8 *)&unit->words_7c[0])[3]);
                        func_001072B8(unit);
                        unit->bytes_90[0] = 0;
                        unit->bytes_90[2] = 0;
                        unit->bytes_90[1] = 0;
                        unit->words_7c[1] = unit->words_7c[2] = -1;
                        unit->flags &= ~0x800000;
                    }
                } else if (func_0012DA10(unit)) {
                    stage_map_clear_selected_unit_route(0);
                } else {
                    /* Retail writes only bytes 2 and 3 before passing all six by value. */
                    Arg167 request;
                    request.b[2] = 0;
                    request.b[3] = 0;
                    func_0016B3BC(request, 0);
                    {
                        u32 flags = unit->flags;
                        /*
                         * A later primary reply will decide whether to commit or resume
                         * editing.
                         */
                        primary_state = 1;
                        unit->flags = flags & ~0x800000;
                    }
                }
            } else {
                unit->bytes_b4[1] = 255;
                D_801F365D |= 1;
                D_801F0E00.slot = D_801F3658;
                D_801F0E04 = func_0012E968(unit);
                stage_map_clear_selected_unit_route(0);
            }
        } else if (D_801F0DE8[0] == 1) {
            D_801F0DE0[0] = 8;
            D_801F0DF0 = 0;
            D_801F365D |= 1;
            /*
             * Mode 1 counts only nonplayer hits. Mode 0 counts a site if present. Mode
             * 2 leaves the count at zero for the ground path.
             */
            if (D_801F105E[0] == 1) {
                s32 i;
                count = 0;
                for (i = 0; ; ++i) {
                    s32 index = (*D_801F0BB0)[i];
                    if (index == -1) break;
                    if (!((*(s32 *)&g_map_unit_ptrs[index]->flags) & 8)) ++count;
                }
            } else {
                count = 0;
            }
            D_801F1078[unit->field_20] = 0;
            if (D_801F105E[0] == 0 && D_801F0BA8[0] != -1) {
                ++count;
                D_801F1078[unit->field_20] = 1;
            }
            D_801F0DF8[0] = count;
            /*
             * A zero count carries the cursor cell into state 8. Multiple hits start
             * the chooser before that state consumes the result.
             */
            if (!count) D_801F0DF4 = hit;
            record = 0;
            if (D_801F105E[0] == 0 && D_801F0BA8[0] != -1) record = &D_801951B0[D_801F0BA8[0]];
            if (D_801F0DF8[0] >= 2) {
                *D_801F0BB0 = stage_map_expand_and_sort_unit_list(*D_801F0BB0, 1);
                stage_map_clear_all_unit_paths();
                stage_map_open_ordered_selection_list(record, *D_801F0BB0, -1);
            }
            func_0015DF10(6);
        } else func_0015DF10(9);
    } else if (*D_800C4BDC & (D_801F0CA0[10] | D_801F0CA0[2])) {
        s32 next_mode = 1;
        /*
         * Request list mode 2 only for target mode 1. Both other target modes open list
         * mode 1.
         */
        switch (D_801F105E[0]) {
        case 0: break;
        case 1: next_mode = 2; break;
        }
        secondary_state = 1;
        D_801F365D |= 1;
        stage_map_clear_all_unit_paths();
        stage_map_open_unit_and_site_list(next_mode);
    } else if (*D_800C4BDC & D_801F0CA0[11]) {
        if (++D_801F105E[0] >= 3) D_801F105E[0] = 0;
        func_0015DF10(6);
    } else if (*D_800C4BDC & D_801F0CA0[15]) {
        D_801F105F[0] ^= 1;
        func_0015DF10(6);
    }
    D_801F0E12[0].primary = primary_state;
    D_801F0E13 = secondary_state;
}

/* Define these after the functions so KMC loads the named doubles. */
static const double D_801EE410 = 0.25;
static const char D_801EE418[32] = "unitcommandnumbererror!\n";
