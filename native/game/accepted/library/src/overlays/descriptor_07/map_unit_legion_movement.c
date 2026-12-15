/*
 * Move a legion on the stage map. The anchor follows waypoints while
 * followers seek positions relative to other slots or along its spline.
 * MapUnit keeps the cell list at +0x68, MovementAux at +0xA0 and an optional
 * RouteRecord at +0xA4. LegionRecord supplies formation and movement type.
 *
 * For movement rate edits, compare both paths in func_0012C788 with the independent
 * 0.005 follower step and the turn check. For spacing edits, keep the 0.8
 * scale in formation placement, fallback distances and error measurements
 * consistent with stage_check_active_legion_support.
 */

#include "common/types.h"
#include "game/army_records.h"
#include "game/boot_euler_matrix.h"
#include "game/map_unit.h"
#include "game/movement_queue_entry.h"
#include "game/ovl03_terrain_height.h"
#include "game/route_record.h"
#include "game/unit_cleanup.h"
#include "game/unit_record_lookup.h"
#include "game/combat_draw_commands.h"
#include "game/stage_map_tile_setup.h"

typedef float f32;

typedef double f64;

typedef struct { u32 flags; u8 pad[4]; f32 x, y, z, field14, angle; } Unit;

/* The reference is a formation slot. Its heading rotates both local offsets. */
typedef struct { u8 reference; u8 pad[3]; f32 forward, sideways; } FormationEntry;

typedef struct RuntimeUnit RuntimeUnit;

typedef struct MovementAux {
    s32 start_cell, goal_cell;
    s32 min_x, min_y, max_x, max_y;
    void *bounds;
    u8 *visited;
    u32 *costs;
    s32 *predecessors;
    s32 search_active, current_cell;
    MovementQueueEntry *queue;
    s32 queue_head, queue_tail;
    u8 *avoidance_mask;
} MovementAux;

typedef struct { f32 x, y, z; } MovementPoint;

/* The three waypoints and the pursuit destination have parallel cell indices. */
typedef struct {
    u8 pad_00[0x20];
    u8 waypoint_count;
    u8 pad_21[3];
    s32 waypoint_cursor;
    MovementPoint goals[4];
    s32 cells[4];
    u8 pad_68[0x28];
    u32 mode_bits;
    u8 pad_94[0x0C];
    MovementAux *search;
    RouteRecord *route;
    s32 *targets;
} UnitMovement;

extern const f64 D_801EE830;
extern const f64 D_801EE838;
extern const f64 D_801EE840;
extern u8 D_800E7AB9;
extern u8 g_scenario_resource_containers[];
extern u16 D_801F36D8[];
extern u8 D_801EB520[][32];
extern f32 D_801F0D98;
extern f32 D_801F0D9C;
extern f32 D_801F0DA0;
extern f32 D_801F0DA4;
extern const f64 D_801EE848;
extern const f64 D_801EE850;

extern u8 D_801F0EBF[];
extern u8 D_801F0ECF[];
extern const f64 D_801EE858;
extern const f64 D_801EE860;
extern const f64 D_801EE868;
extern const f64 D_801EE870;
extern s32 D_801F0DA8;
extern s32 D_801F0DAC;
extern u8 *D_801F0DB0;
extern u16 *D_801F0DB4;

extern f32 func_0002CB80(f32, f32);
extern int map_unit_index_below_limit_or_minus_one(int);
extern f32 func_0002d3e0(f32 first, f32 second);
extern void func_00106CE0(f32 *first, f32 *second, f32 step);
extern void map_unit_step_displacement(RuntimeUnit *unit);
extern void map_unit_set_squad_deployed_flag(const void *unit);
extern void func_0011AB74(f32 value, RuntimeUnit *unit, f32 *x, f32 *z);
extern f32 func_00106E48(RuntimeUnit *unit, f32 x, f32 z);
extern void *resource_free(void *pointer);
extern void func_0011B344(RuntimeUnit *unit);
extern void func_00106F34(RuntimeUnit *unit);
extern void func_00131828(RuntimeUnit *unit);
extern s32 map_unit_is_valid_listed_target(RuntimeUnit *unit, s32 index);
extern void *resource_alloc(u32 bytes);
extern s32 func_00107E38(MovementAux *aux);
extern s32 *func_00107D60(s32 first, s32 last, s32 *predecessors);
extern void func_0011AECC(RuntimeUnit *unit);

static void func_0012D6FC(RuntimeUnit *unit, u8 selector, s32 *state);

/* Indexed images and the display lists used by the stage map. */
u8 D_801E9850[1024] = {
    15, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 15, 15,
    5, 10, 11, 13, 13, 14, 14, 14, 14, 14, 13, 13, 11, 10, 5, 15,
    5, 11, 16, 4, 4, 4, 10, 11, 10, 4, 4, 4, 16, 11, 5, 5,
    5, 11, 4, 3, 3, 3, 4, 4, 4, 3, 3, 3, 4, 11, 5, 5,
    5, 12, 4, 2, 2, 2, 2, 2, 2, 2, 2, 2, 4, 12, 5, 5,
    5, 12, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 3, 12, 5, 5,
    5, 12, 10, 3, 1, 1, 1, 1, 1, 1, 1, 3, 10, 12, 5, 5,
    5, 12, 11, 3, 0, 0, 0, 0, 0, 0, 0, 3, 11, 12, 5, 5,
    5, 12, 11, 3, 0, 0, 0, 0, 0, 0, 0, 3, 11, 12, 5, 5,
    5, 12, 10, 3, 1, 1, 1, 1, 1, 1, 1, 3, 10, 12, 5, 5,
    5, 12, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 3, 12, 5, 5,
    5, 12, 4, 2, 2, 2, 2, 2, 2, 2, 2, 2, 4, 12, 5, 5,
    5, 12, 4, 3, 3, 3, 4, 4, 4, 3, 3, 3, 4, 11, 5, 5,
    5, 11, 16, 4, 4, 4, 10, 11, 10, 4, 4, 4, 16, 11, 5, 5,
    5, 10, 11, 12, 12, 11, 12, 13, 12, 11, 12, 12, 11, 10, 5, 5,
    15, 5, 10, 10, 10, 11, 12, 13, 12, 11, 10, 10, 10, 5, 5, 5,
    15, 15, 5, 11, 11, 12, 12, 13, 12, 12, 11, 11, 5, 5, 5, 15,
    15, 15, 15, 5, 11, 13, 13, 14, 13, 13, 11, 5, 5, 5, 15, 15,
    15, 15, 15, 15, 5, 11, 14, 14, 14, 11, 5, 5, 5, 15, 15, 15,
    15, 15, 15, 15, 15, 5, 11, 14, 11, 5, 5, 5, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 5, 11, 5, 5, 5, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 5, 5, 5, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15, 5, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 5, 5, 5, 5, 5, 15, 15, 15, 15, 5, 5, 5, 5, 15, 15,
    5, 6, 17, 17, 9, 6, 5, 15, 15, 5, 17, 17, 9, 5, 15, 15,
    5, 17, 17, 5, 8, 8, 5, 15, 5, 17, 8, 8, 7, 5, 15, 15,
    5, 17, 17, 5, 8, 8, 5, 15, 5, 5, 8, 8, 7, 5, 15, 15,
    5, 17, 8, 5, 8, 8, 5, 15, 15, 5, 9, 8, 7, 5, 15, 15,
    5, 9, 8, 5, 8, 7, 5, 15, 5, 5, 9, 8, 7, 5, 5, 15,
    5, 6, 8, 8, 7, 6, 5, 15, 5, 17, 8, 7, 7, 7, 5, 15,
    15, 5, 5, 5, 5, 5, 5, 15, 5, 5, 5, 5, 5, 5, 5, 15,
    15, 5, 5, 5, 5, 5, 15, 15, 15, 5, 5, 5, 5, 5, 15, 15,
    5, 6, 17, 17, 9, 6, 5, 15, 5, 6, 17, 17, 9, 6, 5, 15,
    5, 17, 5, 5, 8, 8, 5, 15, 5, 17, 5, 5, 8, 8, 5, 15,
    5, 5, 5, 5, 9, 8, 5, 15, 5, 5, 5, 9, 8, 5, 5, 15,
    15, 5, 17, 9, 8, 6, 5, 15, 15, 5, 5, 5, 8, 8, 5, 15,
    5, 17, 8, 5, 5, 5, 15, 15, 5, 17, 5, 5, 8, 7, 5, 15,
    5, 17, 8, 8, 7, 7, 5, 15, 5, 6, 9, 9, 7, 6, 5, 15,
    5, 5, 5, 5, 5, 5, 5, 15, 15, 5, 5, 5, 5, 5, 5, 15,
    15, 15, 15, 5, 5, 5, 15, 15, 15, 5, 5, 5, 5, 5, 15, 15,
    15, 15, 5, 17, 9, 5, 15, 15, 5, 9, 17, 9, 9, 6, 5, 15,
    15, 5, 17, 8, 8, 5, 15, 15, 5, 17, 5, 5, 5, 5, 15, 15,
    5, 8, 6, 9, 8, 5, 15, 15, 5, 9, 8, 8, 8, 6, 5, 15,
    5, 17, 5, 9, 8, 5, 5, 15, 15, 5, 5, 5, 9, 8, 5, 15,
    5, 9, 9, 8, 8, 8, 5, 15, 5, 17, 9, 5, 9, 7, 5, 15,
    5, 5, 5, 7, 7, 5, 5, 15, 5, 9, 8, 8, 7, 6, 5, 15,
    15, 15, 5, 5, 5, 5, 15, 15, 5, 5, 5, 5, 5, 5, 15, 15,
    15, 5, 5, 5, 5, 5, 15, 15, 15, 5, 5, 5, 5, 5, 15, 15,
    5, 6, 17, 17, 9, 6, 5, 15, 5, 6, 17, 17, 9, 6, 5, 15,
    5, 17, 8, 5, 5, 5, 15, 15, 5, 17, 5, 5, 9, 8, 5, 15,
    5, 17, 8, 9, 8, 6, 5, 15, 5, 5, 5, 5, 8, 7, 5, 15,
    5, 17, 8, 5, 9, 8, 5, 15, 15, 15, 5, 17, 7, 5, 5, 15,
    5, 9, 8, 5, 9, 7, 5, 15, 15, 5, 17, 7, 5, 5, 15, 15,
    5, 6, 8, 8, 7, 6, 5, 15, 15, 5, 17, 7, 5, 15, 15, 15,
    15, 5, 5, 5, 5, 5, 15, 15, 15, 15, 5, 5, 5, 15, 15, 15,
    15, 5, 5, 5, 5, 5, 15, 15, 15, 5, 5, 5, 5, 5, 15, 15,
    5, 6, 17, 17, 9, 6, 5, 15, 5, 6, 17, 17, 9, 6, 5, 15,
    5, 17, 5, 5, 8, 8, 5, 15, 5, 17, 9, 5, 9, 7, 5, 15,
    5, 6, 17, 9, 8, 5, 5, 15, 5, 17, 9, 5, 8, 8, 5, 15,
    5, 17, 5, 5, 8, 8, 5, 15, 5, 6, 9, 8, 8, 8, 5, 15,
    5, 17, 5, 5, 8, 7, 5, 15, 15, 5, 5, 5, 8, 7, 5, 15,
    5, 6, 9, 9, 7, 6, 5, 15, 5, 6, 8, 7, 7, 6, 5, 15,
    15, 5, 5, 5, 5, 5, 5, 15, 15, 5, 5, 5, 5, 5, 5, 15,
};

u8 D_801E9C50[192] = {
    0, 0, 0, 0, 0, 0, 8, 8, 8, 8, 8, 8, 6, 6, 0, 0,
    6, 6, 6, 6, 8, 8, 6, 6, 6, 6, 3, 3, 6, 6, 6, 6,
    0, 1, 1, 1, 1, 0, 9, 7, 7, 7, 7, 8, 6, 0, 1, 1,
    0, 6, 6, 9, 7, 7, 8, 6, 6, 3, 4, 4, 3, 6, 6, 6,
    0, 1, 2, 2, 1, 0, 9, 7, 10, 10, 7, 8, 0, 1, 2, 2,
    1, 0, 9, 7, 10, 10, 7, 8, 3, 4, 5, 5, 4, 3, 6, 6,
    0, 1, 2, 2, 1, 0, 9, 7, 10, 10, 7, 8, 0, 1, 2, 2,
    1, 0, 9, 7, 10, 10, 7, 8, 3, 4, 5, 5, 4, 3, 6, 6,
    0, 1, 1, 1, 1, 0, 9, 7, 7, 7, 7, 8, 6, 0, 1, 1,
    0, 6, 6, 9, 7, 7, 8, 6, 6, 3, 4, 4, 3, 6, 6, 6,
    0, 0, 0, 0, 0, 0, 9, 9, 9, 8, 8, 8, 6, 6, 0, 0,
    6, 6, 6, 6, 9, 9, 6, 6, 6, 6, 3, 3, 6, 6, 6, 6,
};

u8 D_801E9D10[672] = {
    5, 5, 5, 5, 5, 5, 5, 5, 5, 0, 0, 0, 5, 5, 5, 0,
    0, 0, 5, 5, 5, 5, 5, 0, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 0,
    5, 1, 2, 1, 2, 1, 2, 3, 5, 5, 0, 5, 5, 2, 5, 5,
    0, 0, 5, 1, 2, 1, 5, 5, 5, 1, 2, 1, 5, 5, 3, 1,
    2, 1, 1, 1, 3, 5, 5, 2, 1, 2, 1, 2, 1, 3, 5, 5,
    5, 5, 1, 3, 5, 5, 3, 2, 5, 5, 0, 5, 3, 2, 3, 5,
    5, 0, 5, 5, 1, 5, 5, 5, 5, 5, 1, 5, 5, 5, 1, 3,
    5, 5, 5, 3, 1, 5, 5, 5, 2, 5, 5, 5, 5, 1, 5, 5,
    0, 5, 1, 3, 5, 5, 5, 4, 5, 5, 5, 5, 4, 3, 1, 5,
    5, 0, 0, 5, 1, 5, 5, 5, 0, 5, 2, 5, 5, 5, 1, 3,
    5, 0, 5, 5, 1, 5, 5, 5, 4, 5, 5, 5, 5, 5, 5, 5,
    0, 5, 4, 3, 5, 5, 3, 1, 5, 5, 5, 3, 4, 5, 4, 3,
    5, 5, 0, 5, 4, 5, 5, 0, 0, 5, 1, 5, 5, 5, 3, 2,
    5, 5, 5, 5, 5, 5, 5, 5, 1, 3, 5, 5, 1, 5, 5, 5,
    0, 5, 2, 1, 2, 1, 2, 3, 5, 5, 5, 4, 3, 5, 3, 2,
    5, 5, 0, 5, 2, 5, 5, 0, 0, 5, 2, 5, 5, 5, 5, 3,
    2, 1, 1, 3, 5, 5, 5, 5, 1, 2, 1, 2, 1, 5, 5, 0,
    0, 5, 1, 3, 5, 5, 5, 5, 5, 5, 3, 1, 5, 5, 5, 1,
    3, 5, 5, 5, 1, 5, 5, 0, 5, 5, 1, 5, 5, 5, 5, 5,
    5, 5, 5, 1, 3, 5, 5, 5, 2, 3, 5, 5, 2, 5, 5, 0,
    0, 5, 1, 3, 5, 5, 5, 5, 5, 5, 1, 1, 1, 1, 1, 1,
    4, 5, 5, 5, 1, 3, 5, 5, 5, 3, 2, 5, 5, 5, 1, 5,
    5, 0, 5, 3, 1, 5, 5, 5, 4, 5, 5, 5, 5, 5, 5, 0,
    5, 5, 4, 3, 5, 5, 0, 0, 5, 3, 2, 3, 5, 5, 5, 3,
    1, 3, 5, 5, 3, 1, 3, 5, 3, 1, 3, 5, 5, 5, 1, 3,
    5, 5, 5, 3, 1, 5, 5, 5, 1, 5, 5, 5, 5, 1, 5, 5,
    5, 1, 2, 1, 3, 5, 5, 0, 5, 2, 1, 5, 5, 5, 5, 5,
    1, 2, 5, 5, 5, 3, 2, 1, 2, 3, 5, 5, 5, 5, 3, 1,
    2, 1, 1, 1, 3, 5, 5, 2, 1, 2, 1, 2, 1, 3, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 0, 5, 5, 5, 5, 5, 5, 0, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    0, 5, 5, 5, 5, 5, 5, 0, 0, 5, 5, 5, 5, 0, 0, 0,
    5, 5, 5, 5, 0, 5, 5, 5, 5, 5, 5, 5, 0, 0, 5, 5,
    5, 5, 5, 5, 5, 5, 0, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};

u8 D_801E9FB0[1344] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xFD, 0xFD, 0xFD,
    0xFD, 0xFD, 0xFD, 0xFD, 0xFD, 0xFD, 0xFD, 0xFD, 0xFD, 0xFD, 0xFD, 0xFD, 0xFD, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xFD, 0xFD, 0xFD, 0xFD,
    0xFD, 0xFD, 0xFD, 0xFD, 0xFD, 0xFD, 0xFD, 0xFD, 0xFD, 0xFD, 0xFD, 0xFD, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFD, 0xCA, 0xD3, 0xD4, 0xD7, 0xD7, 0xD7, 0xD7, 0xD7, 0xD7, 0xD7, 0xD8, 0xD8,
    0xD8, 0xDE, 0xE7, 0xEE, 0xFD, 0xFD, 0xFD, 0xFD, 0xFD, 0xFD, 0xFD, 0xFD, 0xFD, 0xFD, 0xFD, 0xFD,
    0xFD, 0xFD, 0xFD, 0xFD, 0xEE, 0xE7, 0xDE, 0xDC, 0xDA, 0xD8, 0xD7, 0xD7, 0xD7, 0xD4, 0xD2, 0xD2,
    0xD3, 0xD4, 0xDB, 0xE7, 0xFD, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xD2, 0xCA, 0xDC, 0xDC,
    0xDC, 0xD8, 0xD8, 0xD8, 0xD7, 0xD7, 0xD7, 0xD7, 0xD7, 0xD8, 0xD8, 0xDC, 0xDD, 0xDE, 0xDE, 0xDE,
    0xDE, 0xDE, 0xDE, 0xDE, 0xDE, 0xDE, 0xDE, 0xDE, 0xDE, 0xDE, 0xDE, 0xDD, 0xDC, 0xDC, 0xDC, 0xDC,
    0xD9, 0xD8, 0xD8, 0xD7, 0xD7, 0xD4, 0xD2, 0xD2, 0xD4, 0xD6, 0xE4, 0xEE, 0xFE, 0xFD, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFD, 0xD3, 0xDA, 0xCA, 0xCA, 0xCA, 0xCA, 0xCA, 0xCA, 0xCA, 0xCA, 0xCA, 0xCB,
    0xCC, 0xCD, 0xCD, 0xCE, 0xCF, 0xD0, 0xD1, 0xD1, 0xD1, 0xD1, 0xD1, 0xD1, 0xD1, 0xD1, 0xD1, 0xD1,
    0xD1, 0xD1, 0xD1, 0xD1, 0xD1, 0xD1, 0xD1, 0xD1, 0xD1, 0xD1, 0xD1, 0xD1, 0xD1, 0xD1, 0xD1, 0xD1,
    0xD1, 0xDE, 0xEE, 0xF8, 0xFE, 0xFD, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xD3, 0xDA, 0xCA, 0xF3,
    0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3,
    0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3,
    0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xDE, 0xF8, 0xF8, 0xFE, 0xFE, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFD, 0xD3, 0xD8, 0xCA, 0xF3, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xF3, 0xDE, 0xF8, 0xF8, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xD4, 0xD8, 0xCA, 0xF3,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xF3, 0xDE, 0xF8, 0xF8, 0xFE, 0xFE, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFD, 0xD7, 0xD8, 0xCA, 0xF3, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xF3, 0xDE, 0xF6, 0xF8, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xD7, 0xD8, 0xCA, 0xF3,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xF3, 0xDE, 0xF5, 0xF8, 0xFE, 0xFE, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFD, 0xD7, 0xD8, 0xCB, 0xF3, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xF3, 0xDE, 0xF5, 0xF5, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xD8, 0xD7, 0xCB, 0xF3,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xF3, 0xDE, 0xF4, 0xF4, 0xFE, 0xFE, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFD, 0xD8, 0xD7, 0xCB, 0xF3, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xF3, 0xDE, 0xF1, 0xF2, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xD8, 0xD7, 0xCB, 0xF3,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xF3, 0xDE, 0xF1, 0xF1, 0xFE, 0xFE, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFD, 0xD8, 0xD7, 0xCB, 0xF3, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xF3, 0xDE, 0xF1, 0xF1, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xDE, 0xD7, 0xCC, 0xF3,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xF3, 0xDE, 0xF0, 0xF0, 0xFE, 0xFE, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFD, 0xE7, 0xD7, 0xCD, 0xF3, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xF3, 0xDE, 0xEF, 0xF5, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xEE, 0xD7, 0xCE, 0xF3,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xF3, 0xDE, 0xED, 0xFC, 0xFE, 0xFE, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFD, 0xFD, 0xD8, 0xCE, 0xF3, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xF3, 0xDE, 0xEC, 0xFE, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xDA, 0xCF, 0xF3,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xF3, 0xDE, 0xEC, 0xFE, 0xFE, 0xFE, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xDC, 0xD0, 0xF3, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xF3, 0xDE, 0xEA, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xDD, 0xD1, 0xF3,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xF3, 0xDE, 0xEA, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF,
};

u8 D_801EA4F0[448] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xDE, 0xD1, 0xF3, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xF3, 0xDE, 0xEA, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xDE, 0xD1, 0xF3,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xF3, 0xDE, 0xEA, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xDE, 0xD1, 0xF3, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xF3, 0xDE, 0xEA, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xDE, 0xD1, 0xF3,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xF3, 0xDE, 0xEA, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xDE, 0xD1, 0xF3, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xF3, 0xDE, 0xEA, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xDE, 0xD1, 0xF3,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xF3, 0xDE, 0xEA, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xDE, 0xD1, 0xF3, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xF3, 0xDE, 0xEA, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xDE, 0xD1, 0xF3,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xF3, 0xDE, 0xEA, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF,
};

u8 D_801EA6B0[1344] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xDE, 0xD1, 0xF3, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xF3, 0xDE, 0xEA, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xDE, 0xD1, 0xF3,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xF3, 0xDE, 0xEA, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xDE, 0xD1, 0xF3, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xF3, 0xDE, 0xEA, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xFD, 0xDE, 0xD1, 0xF3,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xF3, 0xDE, 0xEA, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFD, 0xEE, 0xDE, 0xD1, 0xF3, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xF3, 0xDE, 0xEA, 0xFC, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xE7, 0xDD, 0xD1, 0xF3,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xF3, 0xDF, 0xEC, 0xF5, 0xFE, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFD, 0xDE, 0xDD, 0xD1, 0xF3, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xF3, 0xDF, 0xED, 0xED, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xD8, 0xDC, 0xD1, 0xF3,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xF3, 0xE0, 0xEF, 0xEF, 0xFE, 0xFE, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFD, 0xD7, 0xD8, 0xD1, 0xF3, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xF3, 0xE0, 0xEF, 0xF0, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xD4, 0xD7, 0xD1, 0xF3,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xF3, 0xE2, 0xF0, 0xF1, 0xFE, 0xFE, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFD, 0xD3, 0xD7, 0xD1, 0xF3, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xF3, 0xE3, 0xF1, 0xF2, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xD4, 0xD7, 0xD1, 0xF3,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xF3, 0xE5, 0xF4, 0xF5, 0xFE, 0xFE, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFD, 0xD7, 0xD7, 0xD1, 0xF3, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xF3, 0xE6, 0xF8, 0xF8, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xD7, 0xD7, 0xD1, 0xF3,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xF3, 0xE6, 0xF8, 0xF8, 0xFE, 0xFE, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFD, 0xD7, 0xD7, 0xD1, 0xF3, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xF3, 0xE6, 0xF8, 0xF8, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xD7, 0xD7, 0xD1, 0xF3,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xF3, 0xE8, 0xF8, 0xF8, 0xFE, 0xFE, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFD, 0xD7, 0xD5, 0xD1, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3,
    0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3,
    0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3, 0xF3,
    0xF3, 0xE9, 0xF9, 0xF8, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xD4, 0xD4, 0xDE, 0xDE,
    0xDE, 0xDE, 0xDE, 0xDE, 0xDE, 0xDE, 0xDE, 0xDE, 0xDE, 0xDE, 0xDE, 0xDE, 0xDE, 0xDE, 0xDE, 0xDE,
    0xDE, 0xDE, 0xDE, 0xDE, 0xDE, 0xDE, 0xDE, 0xDE, 0xDE, 0xDF, 0xDE, 0xDF, 0xDF, 0xDF, 0xE0, 0xE0,
    0xE3, 0xE3, 0xE3, 0xE3, 0xE3, 0xE3, 0xE5, 0xE6, 0xE9, 0xE9, 0xFB, 0xFB, 0xFE, 0xFE, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFD, 0xD4, 0xE0, 0xEB, 0xF7, 0xF8, 0xF8, 0xF6, 0xF5, 0xF4, 0xF4, 0xF2, 0xF1,
    0xEF, 0xEC, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA,
    0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEC, 0xEF, 0xEF, 0xF1, 0xF4, 0xF5, 0xF6, 0xF8, 0xF8, 0xF8,
    0xFA, 0xFB, 0xFC, 0xFB, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xE1, 0xEB, 0xF7, 0xF8,
    0xF8, 0xF8, 0xF8, 0xF8, 0xF8, 0xF8, 0xF5, 0xF2, 0xF0, 0xED, 0xF5, 0xFC, 0xFE, 0xFE, 0xFE, 0xFE,
    0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFC, 0xF5, 0xED, 0xEF,
    0xF1, 0xF1, 0xF4, 0xF5, 0xF5, 0xF8, 0xF8, 0xF8, 0xF8, 0xFB, 0xFB, 0xFC, 0xFE, 0xFE, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE,
    0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE,
    0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE,
    0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFD, 0xFD, 0xFE,
    0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFE, 0xFE,
    0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFE, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
};

CombatDrawCommand D_801EABF0[10] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD7000002, 0x80008000 },
    { 0xD9C0F9FB, 0x00000000 },
    { 0xD9FFFFFF, 0x00200404 },
    { 0xE200001C, 0x005041C8 },
    { 0xFCFFCBFF, 0xFF94FE7F },
    { 0xDF000000, 0x00000000 },
};

CombatDrawCommand D_801EAC40[3] = {
    { 0x05000204, 0x00000000 },
    { 0x05000406, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};
float D_801EAC58 = 0.0f;
static u32 s_padding_801EAC5C = 0;

s16 D_801EAC60[4][8] = {
    { -48, 48, 0, 0, 0, 0, 0, -32768 },
    { -48, 45, 0, 0, 0, 448, 0, -32768 },
    { 48, 45, 0, 0, 16320, 448, 0, -32768 },
    { 48, 48, 0, 0, 16320, 0, 0, -32768 },
};
s16 D_801EACA0[8] = { 640, 480, 511, 0, 640, 480, 511, 0 };
u16 D_801EACB0 = 0;
static u32 s_padding_801EACB4[3] = { 0 };
u8 D_801EACC0 = 0;
s32 D_801EACC4 = 0;
s32 D_801EACC8 = 60;
s32 D_801EACCC = 0;
s32 D_801EACD0 = 0;
static u32 s_padding_801EACD4[3] = { 0 };

/* Each formation has five slots, with a reference slot and two local displacements. */
static FormationEntry D_801EACE0[9][5] = {
    {
        { 255, { 255, 0, 0 }, 0.0f, 0.0f },
        { 2, { 255, 0, 0 }, 1.0f, 0.0f },
        { 0, { 1, 0, 0 }, 1.0f, 0.0f },
        { 0, { 4, 0, 0 }, -1.0f, 0.0f },
        { 3, { 255, 0, 0 }, -1.0f, 0.0f },
    },
    {
        { 255, { 255, 0, 0 }, 0.0f, 0.0f },
        { 0, { 3, 0, 0 }, 0.0f, 1.0f },
        { 0, { 4, 0, 0 }, 0.0f, -1.0f },
        { 1, { 255, 0, 0 }, 0.0f, 1.0f },
        { 2, { 255, 0, 0 }, 0.0f, -1.0f },
    },
    {
        { 255, { 255, 0, 0 }, 0.0f, 0.0f },
        { 0, { 3, 0, 0 }, 0.7f, -0.7f },
        { 0, { 4, 0, 0 }, -0.7f, 0.7f },
        { 1, { 255, 0, 0 }, 0.7f, -0.7f },
        { 2, { 255, 0, 0 }, -0.7f, 0.7f },
    },
    {
        { 255, { 255, 0, 0 }, 0.0f, 0.0f },
        { 0, { 3, 0, 0 }, 0.7f, 0.7f },
        { 0, { 4, 0, 0 }, -0.7f, -0.7f },
        { 1, { 255, 0, 0 }, 0.7f, 0.7f },
        { 2, { 255, 0, 0 }, -0.7f, -0.7f },
    },
    {
        { 255, { 255, 0, 0 }, 0.0f, 0.0f },
        { 0, { 3, 0, 0 }, 1.0f, 0.0f },
        { 0, { 4, 0, 0 }, -1.0f, 0.0f },
        { 1, { 255, 0, 0 }, 1.0f, 0.0f },
        { 2, { 255, 0, 0 }, -1.0f, 0.0f },
    },
    {
        { 255, { 255, 0, 0 }, 0.0f, 0.0f },
        { 0, { 3, 0, 0 }, -0.7f, 0.7f },
        { 0, { 4, 0, 0 }, -0.7f, -0.7f },
        { 1, { 255, 0, 0 }, -0.7f, 0.7f },
        { 2, { 255, 0, 0 }, -0.7f, -0.7f },
    },
    {
        { 255, { 255, 0, 0 }, 0.0f, 0.0f },
        { 0, { 3, 0, 0 }, 0.7f, 0.7f },
        { 0, { 4, 0, 0 }, 0.7f, -0.7f },
        { 1, { 255, 0, 0 }, -0.7f, 0.7f },
        { 2, { 255, 0, 0 }, -0.7f, -0.7f },
    },
    {
        { 255, { 255, 0, 0 }, 0.0f, 0.0f },
        { 0, { 3, 0, 0 }, 0.7f, 0.7f },
        { 0, { 4, 0, 0 }, 0.7f, -0.7f },
        { 1, { 255, 0, 0 }, 0.7f, 0.7f },
        { 2, { 255, 0, 0 }, 0.7f, -0.7f },
    },
    {
        { 255, { 255, 0, 0 }, 0.0f, 0.0f },
        { 0, { 3, 0, 0 }, -0.7f, 0.7f },
        { 0, { 4, 0, 0 }, -0.7f, -0.7f },
        { 1, { 255, 0, 0 }, 0.7f, 0.7f },
        { 2, { 255, 0, 0 }, 0.7f, -0.7f },
    },
};

static FormationEntry D_801EAEFC[9][5] = {
    {
        { 255, { 255, 0, 0 }, 0.0f, 0.0f },
        { 0, { 255, 0, 0 }, 2.0f, 0.0f },
        { 0, { 255, 0, 0 }, 1.0f, 0.0f },
        { 0, { 255, 0, 0 }, -1.0f, 0.0f },
        { 0, { 255, 0, 0 }, -2.0f, 0.0f },
    },
    {
        { 255, { 255, 0, 0 }, 0.0f, 0.0f },
        { 0, { 255, 0, 0 }, 0.0f, 1.0f },
        { 0, { 255, 0, 0 }, 0.0f, -1.0f },
        { 0, { 255, 0, 0 }, 0.0f, 2.0f },
        { 0, { 255, 0, 0 }, 0.0f, -2.0f },
    },
    {
        { 255, { 255, 0, 0 }, 0.0f, 0.0f },
        { 0, { 255, 0, 0 }, 0.7f, -0.7f },
        { 0, { 255, 0, 0 }, -0.7f, 0.7f },
        { 0, { 255, 0, 0 }, 1.4f, -1.4f },
        { 0, { 255, 0, 0 }, -1.4f, 1.4f },
    },
    {
        { 255, { 255, 0, 0 }, 0.0f, 0.0f },
        { 0, { 255, 0, 0 }, 0.7f, 0.7f },
        { 0, { 255, 0, 0 }, -0.7f, -0.7f },
        { 0, { 255, 0, 0 }, 1.4f, 1.4f },
        { 0, { 255, 0, 0 }, -1.4f, -1.4f },
    },
    {
        { 255, { 255, 0, 0 }, 0.0f, 0.0f },
        { 0, { 255, 0, 0 }, 1.0f, 0.0f },
        { 0, { 255, 0, 0 }, -1.0f, 0.0f },
        { 0, { 255, 0, 0 }, 2.0f, 0.0f },
        { 0, { 255, 0, 0 }, -2.0f, 0.0f },
    },
    {
        { 255, { 255, 0, 0 }, 0.0f, 0.0f },
        { 0, { 255, 0, 0 }, -0.7f, 0.7f },
        { 0, { 255, 0, 0 }, -0.7f, -0.7f },
        { 0, { 255, 0, 0 }, -1.4f, 1.4f },
        { 0, { 255, 0, 0 }, -1.4f, -1.4f },
    },
    {
        { 255, { 255, 0, 0 }, 0.0f, 0.0f },
        { 0, { 255, 0, 0 }, 0.7f, 0.7f },
        { 0, { 255, 0, 0 }, 0.7f, -0.7f },
        { 0, { 255, 0, 0 }, 0.0f, 1.4f },
        { 0, { 255, 0, 0 }, 0.0f, -1.4f },
    },
    {
        { 255, { 255, 0, 0 }, 0.0f, 0.0f },
        { 0, { 255, 0, 0 }, 0.7f, 0.7f },
        { 0, { 255, 0, 0 }, 0.7f, -0.7f },
        { 0, { 255, 0, 0 }, 1.4f, 1.4f },
        { 0, { 255, 0, 0 }, 1.4f, -1.4f },
    },
    {
        { 255, { 255, 0, 0 }, 0.0f, 0.0f },
        { 0, { 255, 0, 0 }, -0.7f, 0.7f },
        { 0, { 255, 0, 0 }, -0.7f, -0.7f },
        { 0, { 255, 0, 0 }, 0.0f, 1.4f },
        { 0, { 255, 0, 0 }, 0.0f, -1.4f },
    },
};

static s32 D_801EB118[9][5] = {
    { 0, 2, 3, 1, 4 },
    { 0, 1, 2, 3, 4 },
    { 0, 1, 2, 3, 4 },
    { 0, 1, 2, 3, 4 },
    { 0, 1, 2, 3, 4 },
    { 0, 1, 2, 3, 4 },
    { 0, 1, 2, 3, 4 },
    { 0, 1, 2, 3, 4 },
    { 0, 1, 2, 3, 4 },
};
static u32 s_padding_801EB1CC = 0;

StageMapTileSetup D_801EB1D0 = {
    {
        { 0xE7000000, 0x00000000 },
        { 0xE200001C, 0x0F0A7008 },
        { 0xE3001201, 0x00000000 },
        { 0xE3000C00, 0x00000000 },
        { 0xE3001001, 0x00008000 },
        { 0xFA000000, 0xFFFFFFFF },
        { 0xD7000002, 0x80008000 },
    },
    0xFD100000, D_801ED070,
    {
        { 0xE8000000, 0x00000000 },
        { 0xF5000100, 0x07000000 },
        { 0xE6000000, 0x00000000 },
        { 0xF0000000, 0x0703C000 },
        { 0xE7000000, 0x00000000 },
    },
    0xFD500000, D_801ECF68,
    {
        { 0xF5500000, 0x07000000 },
        { 0xE6000000, 0x00000000 },
        { 0xF3000000, 0x0707F400 },
        { 0xE7000000, 0x00000000 },
        { 0xF5400400, 0x00000000 },
        { 0xF2000000, 0x0007C03C },
        { 0xDF000000, 0x00000000 },
    },
};
static u32 s_padding_801EB278[2] = { 0 };

/* Panel and resource handles shared with the scenario overlays. */
struct Panel *D_801EB280 = 0;

struct Panel *D_801EB284 = 0;
void *D_801EB288 = 0;
void *D_801EB28C = 0;
void *D_801EB290[7] = { 0 };
void *D_801EB2AC[6] = { 0 };
u8 D_801EB2C4[16] = { 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 19, 19 };
u8 D_801EB2D4 = 255;
u8 D_801EB2D5 = 0;
u8 D_801EB2D6 = 30;
s32 D_801EB2D8 = 0;
static u32 s_padding_801EB2DC = 0;
s32 D_801EB2E0 = 0;
static u32 s_padding_801EB2E4[3] = { 0 };
float D_801EB2F0[8] = { 0.01f, 5.0f, 3.0f, 3.0f, 3.0f, 3.0f, 3.0f, 4.0f };

/* An end command separates each image or mask from the next one. */
static CombatDrawCommand s_end_801EB310[1] = {
    { 0xDF000000, 0x00000000 },
};

u8 D_801EB318[512] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01,
    0x00, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01,
    0x00, 0x0B, 0x00, 0x0B, 0x00, 0x02, 0x00, 0x0F, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01, 0x00, 0x01,
    0x00, 0x01, 0x00, 0x06, 0x00, 0x08, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0x00, 0x01, 0x00, 0x01, 0x00, 0x02, 0x00, 0x04, 0x00, 0x04, 0x00, 0x04, 0x00, 0x08,
    0xFF, 0xFF, 0x00, 0x01, 0x00, 0x01, 0x00, 0x04, 0x00, 0x06, 0x00, 0x06, 0x00, 0x08, 0x00, 0x02,
    0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x02, 0xFF, 0xFF, 0x00, 0x02, 0x00, 0x02, 0x00, 0x02, 0x00, 0x01,
    0x00, 0x04, 0x00, 0x07, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0x00, 0x01, 0x00, 0x01, 0x00, 0x02, 0x00, 0x04, 0x00, 0x02, 0x00, 0x04, 0x00, 0x08,
    0xFF, 0xFF, 0x00, 0x01, 0x00, 0x01, 0x00, 0x04, 0x00, 0x06, 0x00, 0x04, 0x00, 0x08, 0x00, 0x02,
    0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x02, 0xFF, 0xFF, 0x00, 0x02, 0x00, 0x02, 0x00, 0x02, 0x00, 0x01,
    0x00, 0x02, 0x00, 0x07, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0x00, 0x02, 0x00, 0x02, 0x00, 0x02, 0x00, 0x02, 0x00, 0x04, 0x00, 0x06, 0x00, 0x04,
    0xFF, 0xFF, 0x00, 0x02, 0x00, 0x02, 0x00, 0x04, 0x00, 0x04, 0x00, 0x06, 0x00, 0x06, 0x00, 0x02,
    0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x02, 0xFF, 0xFF, 0x00, 0x02, 0x00, 0x02, 0x00, 0x02, 0x00, 0x02,
    0x00, 0x04, 0x00, 0x06, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0x00, 0x01, 0x00, 0x01, 0x00, 0x02, 0x00, 0x04, 0x00, 0x02, 0x00, 0x04, 0x00, 0x08,
    0xFF, 0xFF, 0x00, 0x01, 0x00, 0x01, 0x00, 0x02, 0x00, 0x04, 0x00, 0x04, 0x00, 0x07, 0x00, 0x02,
    0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x02, 0xFF, 0xFF, 0x00, 0x02, 0x00, 0x02, 0x00, 0x02, 0x00, 0x01,
    0x00, 0x02, 0x00, 0x07, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0x00, 0x02, 0x00, 0x02, 0x00, 0x02, 0x00, 0x04, 0x00, 0x04, 0x00, 0x02, 0x00, 0x08,
    0xFF, 0xFF, 0x00, 0x02, 0x00, 0x02, 0x00, 0x04, 0x00, 0x06, 0x00, 0x06, 0x00, 0x08, 0x00, 0x02,
    0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x02, 0xFF, 0xFF, 0x00, 0x02, 0x00, 0x02, 0x00, 0x02, 0x00, 0x02,
    0x00, 0x05, 0x00, 0x05, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
};

static CombatDrawCommand s_end_801EB518[1] = {
    { 0xDF000000, 0x00000000 },
};

u8 D_801EB520[32][32] = {
    {
        1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1,
    },
    {
        1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1,
    },
    {
        1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1,
    },
    {
        1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1,
    },
    {
        1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1,
    },
    {
        1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1,
    },
    {
        1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1,
    },
    {
        1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1,
    },
    {
        1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1,
    },
    {
        1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1,
    },
    {
        1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1,
    },
    {
        1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1,
    },
    {
        1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1,
    },
    {
        1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1,
    },
    {
        1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1,
    },
    {
        1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1,
    },
    {
        1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1,
    },
    {
        1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1,
    },
    {
        1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1,
    },
    {
        1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1,
    },
    {
        1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1,
    },
    {
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    },
    {
        1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1,
    },
    {
        1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1,
    },
    {
        1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1,
    },
    {
        1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1,
    },
    {
        1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1,
    },
    {
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    },
    {
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    },
    {
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    },
    {
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    },
    {
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    },
};

static CombatDrawCommand s_end_801EB920[1] = {
    { 0xDF000000, 0x00000000 },
};

u16 D_801EB928[1024] = {
    0x0843, 0x0843, 0x0843, 0x0843, 0x0843, 0x0843, 0x0843, 0x0843,
    0x0843, 0x0843, 0x0843, 0x0843, 0x0843, 0x0843, 0x0843, 0x0843,
    0x0843, 0x0843, 0x0843, 0x0843, 0x0843, 0x0843, 0x0843, 0x0843,
    0x0843, 0x0843, 0x0843, 0x0843, 0x0843, 0x0843, 0x0843, 0x0843,
    0x1085, 0x1085, 0x1045, 0x1085, 0x1083, 0x1085, 0x0885, 0x1085,
    0x1085, 0x1085, 0x1085, 0x1085, 0x1045, 0x1083, 0x1085, 0x1085,
    0x1085, 0x1083, 0x1045, 0x1085, 0x1085, 0x1085, 0x1085, 0x1083,
    0x1085, 0x1085, 0x0845, 0x1085, 0x1083, 0x0885, 0x1085, 0x1085,
    0x18C7, 0x10C5, 0x18C7, 0x18C7, 0x18C7, 0x1885, 0x10C7, 0x1887,
    0x10C7, 0x18C7, 0x10C7, 0x18C7, 0x10C5, 0x1887, 0x18C7, 0x10C5,
    0x1887, 0x18C7, 0x18C5, 0x18C7, 0x18C7, 0x18C7, 0x18C5, 0x18C7,
    0x1887, 0x10C5, 0x18C7, 0x18C7, 0x18C7, 0x18C5, 0x1887, 0x18C7,
    0x2109, 0x18C9, 0x2107, 0x2109, 0x2109, 0x2109, 0x20C9, 0x2107,
    0x18C9, 0x2109, 0x2107, 0x1909, 0x20C9, 0x2109, 0x2109, 0x2107,
    0x2109, 0x1909, 0x2109, 0x2109, 0x20C9, 0x2109, 0x18C7, 0x2109,
    0x2107, 0x2109, 0x18C7, 0x2109, 0x1909, 0x2109, 0x2107, 0x2109,
    0x2949, 0x2949, 0x2909, 0x290B, 0x214B, 0x210B, 0x2909, 0x2109,
    0x210B, 0x210B, 0x2149, 0x2109, 0x294B, 0x2109, 0x290B, 0x2149,
    0x294B, 0x2949, 0x2109, 0x210B, 0x214B, 0x2109, 0x2109, 0x214B,
    0x2149, 0x210B, 0x2909, 0x294B, 0x2909, 0x214B, 0x210B, 0x294B,
    0x294B, 0x314D, 0x294B, 0x314B, 0x298B, 0x294B, 0x314D, 0x294B,
    0x298B, 0x294D, 0x318B, 0x294B, 0x298D, 0x294B, 0x318B, 0x294B,
    0x314B, 0x298B, 0x294B, 0x314B, 0x294D, 0x298B, 0x294D, 0x314B,
    0x298B, 0x294B, 0x294B, 0x298B, 0x294D, 0x298B, 0x314D, 0x294B,
    0x318D, 0x318D, 0x398D, 0x318D, 0x318D, 0x31CD, 0x318F, 0x318D,
    0x398D, 0x318D, 0x318D, 0x318D, 0x318D, 0x318D, 0x318F, 0x398D,
    0x31CD, 0x318D, 0x318D, 0x318D, 0x318D, 0x398D, 0x318D, 0x318D,
    0x318D, 0x318D, 0x318D, 0x31CD, 0x318D, 0x318D, 0x318D, 0x318D,
    0x39CF, 0x39CF, 0x39CF, 0x39CF, 0x39CF, 0x39CF, 0x39CF, 0x39CF,
    0x39CF, 0x39CF, 0x39CF, 0x39CF, 0x39CF, 0x39CF, 0x39CF, 0x39CF,
    0x39CF, 0x39CF, 0x39CF, 0x39CF, 0x39CF, 0x39CF, 0x39CF, 0x39CF,
    0x39CF, 0x39CF, 0x39CF, 0x39CF, 0x39CF, 0x39CF, 0x39CF, 0x39CF,
    0x4211, 0x4211, 0x4211, 0x4211, 0x4211, 0x4211, 0x4211, 0x4211,
    0x4211, 0x4211, 0x4211, 0x4211, 0x4211, 0x4211, 0x4211, 0x4211,
    0x4211, 0x4211, 0x4211, 0x4211, 0x4211, 0x4211, 0x4211, 0x4211,
    0x4211, 0x4211, 0x4211, 0x4211, 0x4211, 0x4211, 0x4211, 0x4211,
    0x4A53, 0x4A53, 0x4A53, 0x4A53, 0x4A53, 0x4A53, 0x4A53, 0x4A53,
    0x4A53, 0x4A53, 0x4A53, 0x4A53, 0x4A53, 0x4251, 0x4A53, 0x4A53,
    0x4A53, 0x4A53, 0x4A53, 0x4A53, 0x4A53, 0x4A53, 0x4A53, 0x4A53,
    0x4A53, 0x4A53, 0x4A53, 0x4A53, 0x4A53, 0x4A53, 0x4A53, 0x4A13,
    0x5295, 0x5295, 0x5295, 0x5295, 0x5295, 0x5295, 0x5295, 0x5295,
    0x5295, 0x5295, 0x5295, 0x5295, 0x5295, 0x5295, 0x5295, 0x5295,
    0x5295, 0x5295, 0x5295, 0x5295, 0x5295, 0x5295, 0x5295, 0x5295,
    0x5295, 0x5295, 0x5295, 0x5255, 0x5295, 0x5295, 0x5295, 0x5295,
    0x5AD7, 0x5AD7, 0x5AD7, 0x5AD7, 0x5AD7, 0x5AD7, 0x5AD7, 0x5AD7,
    0x5A97, 0x5AD7, 0x5AD7, 0x5AD7, 0x5AD7, 0x5AD7, 0x5AD7, 0x5AD7,
    0x5AD7, 0x5AD7, 0x5A97, 0x5AD7, 0x5AD7, 0x5AD7, 0x5AD7, 0x5AD7,
    0x5AD7, 0x5AD7, 0x5AD7, 0x5AD7, 0x52D7, 0x5AD7, 0x5AD7, 0x5AD7,
    0x6319, 0x5B19, 0x6317, 0x6319, 0x6319, 0x6319, 0x6319, 0x6319,
    0x62D9, 0x6319, 0x6317, 0x6319, 0x6317, 0x6319, 0x6317, 0x6319,
    0x62D9, 0x5B19, 0x6317, 0x6319, 0x6317, 0x5B19, 0x6319, 0x6319,
    0x6319, 0x6319, 0x6319, 0x6319, 0x6319, 0x6319, 0x6319, 0x5B19,
    0x6B19, 0x6319, 0x6319, 0x6B5B, 0x6B19, 0x6359, 0x631B, 0x6319,
    0x631B, 0x6B1B, 0x6319, 0x6319, 0x631B, 0x6319, 0x6B59, 0x6B19,
    0x635B, 0x6319, 0x6B19, 0x6319, 0x631B, 0x6B5B, 0x6319, 0x6319,
    0x6B19, 0x6319, 0x631B, 0x6B19, 0x6319, 0x6319, 0x6319, 0x6319,
    0x6B5B, 0x735B, 0x6B5B, 0x6B9B, 0x735B, 0x6B5B, 0x735D, 0x6B5B,
    0x739D, 0x6B5B, 0x735B, 0x6B5B, 0x6B9D, 0x735B, 0x6B5B, 0x6B9D,
    0x6B5B, 0x6B5D, 0x6B9B, 0x6B5B, 0x6B5B, 0x739D, 0x6B5B, 0x739B,
    0x6B5B, 0x735D, 0x6B5B, 0x6B9B, 0x735B, 0x6B5B, 0x739B, 0x6B5B,
    0x739D, 0x739D, 0x739F, 0x739D, 0x739D, 0x7B9D, 0x73DD, 0x739F,
    0x739D, 0x7B9D, 0x739D, 0x739D, 0x739D, 0x7B9D, 0x739D, 0x739D,
    0x739F, 0x739D, 0x739D, 0x739D, 0x739D, 0x7B9D, 0x739D, 0x73DD,
    0x739D, 0x739F, 0x739D, 0x739D, 0x739D, 0x739D, 0x739D, 0x739D,
    0x7BDF, 0x7BDF, 0x7BDF, 0x7BDF, 0x7BDF, 0x7BDF, 0x7BDF, 0x7BDF,
    0x7BDF, 0x7BDF, 0x7BDF, 0x7BDF, 0x7BDF, 0x7BDF, 0x7BDF, 0x7BDF,
    0x7BDF, 0x7BDF, 0x7BDF, 0x7BDF, 0x7BDF, 0x7BDF, 0x7BDF, 0x7BDF,
    0x7BDF, 0x7BDF, 0x7BDF, 0x7BDF, 0x7BDF, 0x7BDF, 0x7BDF, 0x7BDF,
    0x8421, 0x8421, 0x8421, 0x8421, 0x8421, 0x8421, 0x8421, 0x8421,
    0x8421, 0x8421, 0x8421, 0x8421, 0x8421, 0x8421, 0x8421, 0x8421,
    0x8421, 0x8421, 0x8421, 0x8421, 0x8421, 0x8421, 0x8421, 0x8421,
    0x8421, 0x8421, 0x8421, 0x8421, 0x8421, 0x8421, 0x8421, 0x8421,
    0x8C63, 0x8C63, 0x8C63, 0x8C63, 0x8C63, 0x8C23, 0x8C63, 0x8C63,
    0x8C63, 0x8C63, 0x8C23, 0x8C63, 0x8C63, 0x8C63, 0x8C63, 0x8463,
    0x8C21, 0x8C63, 0x8C63, 0x8C63, 0x8C63, 0x8C63, 0x8C63, 0x8C63,
    0x8C63, 0x8C63, 0x8C63, 0x8C63, 0x8463, 0x8C63, 0x8C63, 0x8C63,
    0x94A5, 0x94A5, 0x94A5, 0x9463, 0x8CA5, 0x9465, 0x94A5, 0x8CA5,
    0x94A3, 0x9465, 0x8CA5, 0x94A5, 0x9465, 0x94A5, 0x94A5, 0x8C65,
    0x94A5, 0x94A5, 0x8CA5, 0x94A3, 0x9465, 0x8CA3, 0x94A5, 0x94A3,
    0x9465, 0x94A5, 0x9465, 0x94A3, 0x94A5, 0x94A5, 0x8CA3, 0x9465,
    0x9CE7, 0x9CA7, 0x94E5, 0x9CE7, 0x9CE5, 0x94E7, 0x9CE5, 0x9CE7,
    0x9CE7, 0x9CE5, 0x9CE7, 0x9CA5, 0x9CE7, 0x9CE5, 0x9CE7, 0x9CA7,
    0x9CE5, 0x9CA7, 0x9CE7, 0x9CE7, 0x9CA7, 0x9CE5, 0x9CE7, 0x9CA7,
    0x9CE7, 0x9CE7, 0x94A5, 0x9CE7, 0x94E7, 0x9CA7, 0x94E5, 0x9CE7,
    0xA529, 0xA529, 0xA529, 0xA527, 0xA527, 0xA529, 0xA529, 0xA529,
    0xA529, 0xA527, 0xA527, 0xA529, 0xA529, 0xA529, 0xA529, 0xA529,
    0xA529, 0xA529, 0xA529, 0xA527, 0x9D27, 0x9D29, 0xA529, 0x9D29,
    0xA527, 0xA527, 0xA4E9, 0xA4E9, 0xA529, 0x9D29, 0x9CE9, 0xA4E9,
    0xA529, 0xAD69, 0xA529, 0xA529, 0xA529, 0xA529, 0xA529, 0xA529,
    0xA529, 0xA529, 0xA529, 0xA529, 0xA529, 0xA569, 0xA529, 0xA529,
    0xA529, 0xA529, 0xA529, 0xA529, 0xA529, 0xA529, 0xA529, 0xA529,
    0xA529, 0xA529, 0xA529, 0xA52B, 0xA529, 0xA529, 0xAD29, 0xA529,
    0xAD6B, 0xAD6B, 0xAD6B, 0xB5AB, 0xAD6B, 0xAD6B, 0xAD6B, 0xAD6B,
    0xAD6B, 0xAD6B, 0xAD6B, 0xAD6B, 0xAD6B, 0xAD6B, 0xAD6B, 0xAD6B,
    0xAD6B, 0xADAB, 0xB56B, 0xAD6B, 0xAD6B, 0xAD6B, 0xAD6B, 0xAD6B,
    0xAD6B, 0xAD6B, 0xB56B, 0xAD6B, 0xAD6B, 0xAD6B, 0xB56B, 0xAD6B,
    0xB5AD, 0xB5AD, 0xB5ED, 0xB5AD, 0xB5AD, 0xB5AD, 0xB5AD, 0xB5AD,
    0xB5AD, 0xB5AD, 0xB5AF, 0xB5AD, 0xB5AD, 0xB5AD, 0xB5AD, 0xB5AD,
    0xB5AD, 0xBDAD, 0xB5AD, 0xB5AD, 0xB5AD, 0xB5AD, 0xB5AD, 0xB5AD,
    0xB5AD, 0xBDAD, 0xB5AD, 0xB5AD, 0xB5AD, 0xB5AD, 0xB5ED, 0xB5AD,
    0xBDEF, 0xBDEF, 0xBDEF, 0xBDEF, 0xBDEF, 0xBDEF, 0xBDEF, 0xBDEF,
    0xBDEF, 0xBDEF, 0xBDEF, 0xBDEF, 0xBDEF, 0xBDEF, 0xBDEF, 0xBDEF,
    0xBDEF, 0xBDEF, 0xBDEF, 0xBDEF, 0xBDEF, 0xBDEF, 0xBDEF, 0xBDEF,
    0xBDEF, 0xBDEF, 0xBDEF, 0xBDEF, 0xBDEF, 0xBDEF, 0xBDEF, 0xBDEF,
    0xC631, 0xC631, 0xC631, 0xC631, 0xC631, 0xC631, 0xC631, 0xC631,
    0xC631, 0xC631, 0xC631, 0xC631, 0xC631, 0xC631, 0xC631, 0xC631,
    0xC631, 0xC631, 0xC631, 0xC631, 0xC631, 0xC631, 0xC631, 0xC631,
    0xC631, 0xC631, 0xC631, 0xC631, 0xC631, 0xC631, 0xC631, 0xC631,
    0xCE73, 0xCE73, 0xCE73, 0xCE73, 0xCE73, 0xCE33, 0xCE73, 0xCE73,
    0xCE73, 0xC673, 0xCE71, 0xCE73, 0xCE73, 0xC673, 0xCE73, 0xCE73,
    0xC673, 0xCE73, 0xCE71, 0xCE73, 0xCE33, 0xCE73, 0xC673, 0xCE71,
    0xCE73, 0xCE73, 0xCE71, 0xCE73, 0xCE33, 0xC671, 0xCE73, 0xCE73,
    0xD6B5, 0xD6B3, 0xCE75, 0xD6B5, 0xD6B5, 0xD673, 0xCEB5, 0xD6B5,
    0xD6B5, 0xD6B5, 0xD673, 0xD6B5, 0xD675, 0xD6B3, 0xD6B5, 0xD675,
    0xCEB5, 0xD675, 0xD6B5, 0xD6B5, 0xCE73, 0xD6B5, 0xCEB3, 0xD6B5,
    0xD6B5, 0xCEB3, 0xD675, 0xD6B3, 0xCE75, 0xD6B5, 0xD6B3, 0xCE75,
    0xDEF7, 0xDEF5, 0xD6F7, 0xDEF7, 0xDEB5, 0xDEF7, 0xD6B7, 0xDEF7,
    0xD6F7, 0xDEF5, 0xD6B7, 0xDEF5, 0xDEF7, 0xD6F7, 0xDEF5, 0xDEF7,
    0xD6B5, 0xDEF7, 0xDEB5, 0xDEF7, 0xD6B5, 0xDEF7, 0xDEF7, 0xD6F5,
    0xDEB7, 0xDEF5, 0xDEB7, 0xD6F7, 0xDEF7, 0xDEB7, 0xDEF7, 0xD6F5,
    0xE739, 0xE737, 0xE737, 0xDF39, 0xDF39, 0xE6F7, 0xDEF7, 0xDF37,
    0xE739, 0xE739, 0xE6F9, 0xDEF9, 0xDF39, 0xE6F7, 0xDEF7, 0xE739,
    0xE737, 0xDF39, 0xDEF9, 0xE6F7, 0xE6F7, 0xE6F9, 0xDEF7, 0xDF39,
    0xE737, 0xE6F7, 0xE6F9, 0xE6F9, 0xDF39, 0xDF39, 0xE6F9, 0xDEF9,
    0xE739, 0xE73B, 0xE739, 0xE779, 0xE739, 0xEF39, 0xE73B, 0xE739,
    0xE73B, 0xE739, 0xE73B, 0xE739, 0xEF39, 0xE77B, 0xE739, 0xE739,
    0xE739, 0xE77B, 0xE739, 0xE739, 0xE739, 0xEF3B, 0xE739, 0xE739,
    0xE77B, 0xE739, 0xEF3B, 0xE739, 0xE739, 0xE779, 0xE739, 0xE739,
};

static CombatDrawCommand s_end_801EC128[1] = {
    { 0xDF000000, 0x00000000 },
};

u8 D_801EC130[1024] = {
    0x07, 0x07, 0x08, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x08, 0x07,
    0x08, 0x07, 0x07, 0x08, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x07, 0x08,
    0x0E, 0x0F, 0x0E, 0x0E, 0x0E, 0x0E, 0x0E, 0x0E, 0x0E, 0x0E, 0x0E, 0x0F, 0x0E, 0x0E, 0x0E, 0x0E,
    0x0E, 0x0F, 0x0E, 0x0E, 0x0E, 0x0E, 0x0E, 0x0E, 0x0E, 0x0F, 0x0E, 0x0E, 0x0E, 0x0E, 0x0E, 0x0E,
    0x15, 0x15, 0x15, 0x15, 0x15, 0x16, 0x16, 0x15, 0x15, 0x15, 0x15, 0x15, 0x15, 0x16, 0x15, 0x16,
    0x15, 0x15, 0x15, 0x15, 0x15, 0x15, 0x15, 0x15, 0x16, 0x15, 0x15, 0x15, 0x15, 0x15, 0x16, 0x15,
    0x1C, 0x1D, 0x1C, 0x1C, 0x1C, 0x1C, 0x1D, 0x1C, 0x1D, 0x1C, 0x1C, 0x1C, 0x1D, 0x1C, 0x1C, 0x1C,
    0x1C, 0x1C, 0x1C, 0x1C, 0x1D, 0x1D, 0x1C, 0x1C, 0x1C, 0x1C, 0x1D, 0x1C, 0x1C, 0x1C, 0x1C, 0x1C,
    0x24, 0x24, 0x23, 0x24, 0x23, 0x23, 0x23, 0x23, 0x23, 0x23, 0x24, 0x23, 0x24, 0x23, 0x23, 0x24,
    0x24, 0x24, 0x23, 0x23, 0x24, 0x23, 0x23, 0x24, 0x24, 0x23, 0x24, 0x23, 0x24, 0x23, 0x23, 0x24,
    0x2B, 0x2B, 0x2B, 0x2B, 0x2A, 0x2A, 0x2A, 0x2A, 0x2B, 0x2B, 0x2A, 0x2A, 0x2B, 0x2B, 0x2A, 0x2B,
    0x2A, 0x2B, 0x2B, 0x2B, 0x2B, 0x2A, 0x2B, 0x2B, 0x2A, 0x2A, 0x2A, 0x2B, 0x2B, 0x2A, 0x2B, 0x2B,
    0x32, 0x32, 0x32, 0x32, 0x31, 0x32, 0x32, 0x32, 0x32, 0x32, 0x32, 0x32, 0x32, 0x31, 0x31, 0x32,
    0x31, 0x32, 0x32, 0x32, 0x31, 0x31, 0x31, 0x32, 0x32, 0x32, 0x31, 0x32, 0x32, 0x31, 0x31, 0x32,
    0x39, 0x39, 0x39, 0x39, 0x38, 0x39, 0x39, 0x39, 0x38, 0x39, 0x39, 0x38, 0x38, 0x38, 0x39, 0x39,
    0x39, 0x39, 0x38, 0x39, 0x39, 0x39, 0x38, 0x39, 0x38, 0x39, 0x39, 0x39, 0x39, 0x39, 0x39, 0x39,
    0x40, 0x40, 0x40, 0x3F, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40,
    0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x3F, 0x40, 0x40, 0x3F, 0x40, 0x40, 0x40, 0x40,
    0x47, 0x47, 0x47, 0x47, 0x47, 0x47, 0x47, 0x47, 0x46, 0x47, 0x47, 0x47, 0x47, 0x47, 0x47, 0x47,
    0x47, 0x47, 0x47, 0x47, 0x47, 0x47, 0x46, 0x47, 0x47, 0x47, 0x47, 0x47, 0x47, 0x46, 0x47, 0x46,
    0x4E, 0x4E, 0x4E, 0x4E, 0x4E, 0x4E, 0x4E, 0x4E, 0x4E, 0x4E, 0x4E, 0x4E, 0x4E, 0x4E, 0x4E, 0x4E,
    0x4E, 0x4E, 0x4E, 0x4E, 0x4E, 0x4E, 0x4E, 0x4E, 0x4E, 0x4E, 0x4E, 0x4D, 0x4E, 0x4E, 0x4E, 0x4E,
    0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x56, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55,
    0x55, 0x55, 0x56, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55,
    0x5C, 0x5C, 0x5C, 0x5C, 0x5C, 0x5C, 0x5C, 0x5C, 0x5D, 0x5C, 0x5C, 0x5C, 0x5C, 0x5C, 0x5C, 0x5C,
    0x5D, 0x5C, 0x5C, 0x5C, 0x5C, 0x5C, 0x5C, 0x5C, 0x5C, 0x5C, 0x5C, 0x5C, 0x5C, 0x5C, 0x5C, 0x5C,
    0x63, 0x63, 0x63, 0x64, 0x63, 0x64, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x64, 0x63,
    0x64, 0x63, 0x63, 0x63, 0x63, 0x64, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63,
    0x6A, 0x6A, 0x6A, 0x6B, 0x6A, 0x6A, 0x6A, 0x6A, 0x6B, 0x6A, 0x6A, 0x6A, 0x6B, 0x6A, 0x6A, 0x6B,
    0x6B, 0x6B, 0x6A, 0x6A, 0x6A, 0x6B, 0x6B, 0x6A, 0x6A, 0x6A, 0x6A, 0x6B, 0x6A, 0x6B, 0x6A, 0x6A,
    0x71, 0x71, 0x72, 0x72, 0x72, 0x71, 0x72, 0x71, 0x72, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71,
    0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x72, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71, 0x71,
    0x79, 0x79, 0x78, 0x78, 0x79, 0x79, 0x78, 0x79, 0x78, 0x78, 0x79, 0x79, 0x79, 0x78, 0x79, 0x78,
    0x78, 0x79, 0x79, 0x79, 0x79, 0x78, 0x79, 0x78, 0x79, 0x78, 0x78, 0x79, 0x79, 0x79, 0x79, 0x78,
    0x80, 0x80, 0x80, 0x7F, 0x80, 0x7F, 0x7F, 0x80, 0x80, 0x7F, 0x7F, 0x80, 0x80, 0x7F, 0x80, 0x7F,
    0x80, 0x7F, 0x7F, 0x7F, 0x7F, 0x80, 0x7F, 0x80, 0x80, 0x7F, 0x7F, 0x7F, 0x7F, 0x80, 0x80, 0x80,
    0x87, 0x87, 0x87, 0x86, 0x87, 0x86, 0x87, 0x86, 0x86, 0x87, 0x86, 0x87, 0x87, 0x87, 0x86, 0x87,
    0x86, 0x86, 0x86, 0x87, 0x87, 0x87, 0x87, 0x87, 0x86, 0x87, 0x87, 0x87, 0x87, 0x86, 0x87, 0x87,
    0x8E, 0x8E, 0x8E, 0x8D, 0x8D, 0x8E, 0x8E, 0x8E, 0x8E, 0x8D, 0x8E, 0x8E, 0x8D, 0x8D, 0x8D, 0x8E,
    0x8E, 0x8E, 0x8E, 0x8E, 0x8D, 0x8E, 0x8E, 0x8E, 0x8D, 0x8D, 0x8E, 0x8E, 0x8E, 0x8E, 0x8E, 0x8D,
    0x94, 0x95, 0x95, 0x95, 0x95, 0x95, 0x95, 0x95, 0x95, 0x95, 0x95, 0x94, 0x95, 0x95, 0x95, 0x94,
    0x94, 0x95, 0x95, 0x95, 0x94, 0x95, 0x95, 0x94, 0x94, 0x94, 0x95, 0x95, 0x95, 0x94, 0x95, 0x95,
    0x9C, 0x9C, 0x9C, 0x9C, 0x9C, 0x9C, 0x9C, 0x9C, 0x9C, 0x9C, 0x9C, 0x9C, 0x9C, 0x9C, 0x9C, 0x9C,
    0x9C, 0x9C, 0x9C, 0x9C, 0x9C, 0x9C, 0x9C, 0x9C, 0x9C, 0x9C, 0x9B, 0x9C, 0x9C, 0x9C, 0x9B, 0x9C,
    0xA2, 0xA3, 0xA3, 0xA3, 0xA3, 0xA3, 0xA3, 0xA3, 0xA3, 0xA3, 0xA3, 0xA3, 0xA3, 0xA2, 0xA3, 0xA3,
    0xA3, 0xA3, 0xA3, 0xA3, 0xA3, 0xA3, 0xA3, 0xA3, 0xA3, 0xA3, 0xA3, 0xA3, 0xA3, 0xA3, 0xA3, 0xA3,
    0xAA, 0xAA, 0xAA, 0xAB, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA,
    0xAA, 0xAB, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA,
    0xB2, 0xB1, 0xB2, 0xB1, 0xB1, 0xB1, 0xB1, 0xB1, 0xB1, 0xB1, 0xB1, 0xB1, 0xB1, 0xB1, 0xB1, 0xB1,
    0xB1, 0xB1, 0xB1, 0xB1, 0xB1, 0xB1, 0xB1, 0xB1, 0xB1, 0xB1, 0xB1, 0xB1, 0xB1, 0xB2, 0xB1, 0xB1,
    0xB8, 0xB9, 0xB8, 0xB8, 0xB8, 0xB8, 0xB9, 0xB8, 0xB8, 0xB8, 0xB8, 0xB8, 0xB8, 0xB8, 0xB8, 0xB8,
    0xB8, 0xB9, 0xB8, 0xB8, 0xB8, 0xB8, 0xB8, 0xB9, 0xB9, 0xB8, 0xB8, 0xB9, 0xB8, 0xB8, 0xB8, 0xB8,
    0xBF, 0xBF, 0xBF, 0xBF, 0xC0, 0xBF, 0xBF, 0xC0, 0xC0, 0xC0, 0xC0, 0xC0, 0xC0, 0xBF, 0xBF, 0xBF,
    0xBF, 0xBF, 0xBF, 0xC0, 0xC0, 0xBF, 0xBF, 0xBF, 0xBF, 0xC0, 0xBF, 0xC0, 0xBF, 0xC0, 0xBF, 0xBF,
    0xC6, 0xC6, 0xC6, 0xC6, 0xC7, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6,
    0xC7, 0xC7, 0xC6, 0xC7, 0xC6, 0xC7, 0xC7, 0xC7, 0xC7, 0xC6, 0xC6, 0xC7, 0xC6, 0xC7, 0xC6, 0xC6,
    0xCD, 0xCD, 0xCE, 0xCD, 0xCE, 0xCD, 0xCE, 0xCE, 0xCE, 0xCE, 0xCD, 0xCD, 0xCE, 0xCD, 0xCE, 0xCD,
    0xCD, 0xCE, 0xCE, 0xCE, 0xCD, 0xCE, 0xCD, 0xCE, 0xCE, 0xCE, 0xCD, 0xCD, 0xCE, 0xCE, 0xCE, 0xCD,
    0xD4, 0xD4, 0xD4, 0xD4, 0xD5, 0xD5, 0xD4, 0xD5, 0xD5, 0xD5, 0xD4, 0xD4, 0xD4, 0xD4, 0xD4, 0xD4,
    0xD5, 0xD4, 0xD5, 0xD4, 0xD5, 0xD4, 0xD4, 0xD4, 0xD5, 0xD5, 0xD4, 0xD5, 0xD5, 0xD4, 0xD4, 0xD4,
    0xDC, 0xDC, 0xDC, 0xDC, 0xDC, 0xDB, 0xDC, 0xDC, 0xDC, 0xDC, 0xDB, 0xDB, 0xDC, 0xDB, 0xDB, 0xDC,
    0xDC, 0xDC, 0xDB, 0xDB, 0xDB, 0xDB, 0xDB, 0xDC, 0xDC, 0xDB, 0xDB, 0xDB, 0xDC, 0xDC, 0xDB, 0xDB,
    0xE3, 0xE3, 0xE3, 0xE2, 0xE3, 0xE3, 0xE3, 0xE3, 0xE3, 0xE3, 0xE3, 0xE3, 0xE3, 0xE2, 0xE2, 0xE2,
    0xE2, 0xE3, 0xE3, 0xE3, 0xE3, 0xE3, 0xE3, 0xE3, 0xE2, 0xE3, 0xE3, 0xE3, 0xE3, 0xE2, 0xE3, 0xE3,
};

const char D_801F0AA0[48] = "Something Error on ms/ms_encount.c\n ";

/* === Formation slots and spacing === */

/*
 * Write five squad indices to slots from the legion bytes at +2 through +6.
 * Formations 1 to 8 preserve order. Pattern 0 fills empty slots 2 and 3 from
 * 1 and 4 respectively, marking the vacated copies 0xFF. Other selectors
 * leave the output untouched.
 */
void func_0012AE10(u8 *slots, u8 *legion, u8 formation)
{
    LegionRecord *record = (LegionRecord *)legion;

    switch (formation) {
    case 1: case 2: case 3: case 4:
    case 5: case 6: case 7: case 8:
        slots[0] = record->squads[0];
        slots[1] = record->squads[1];
        slots[2] = record->squads[2];
        slots[3] = record->squads[3];
        slots[4] = record->squads[4];
        break;
    case 0:
        slots[0] = record->squads[0];
        slots[2] = record->squads[2];
        if (slots[2] == 0xFF) {
            slots[2] = record->squads[1];
            slots[1] = 0xFF;
        } else {
            slots[1] = record->squads[1];
        }
        slots[3] = record->squads[3];
        if (slots[3] == 0xFF) {
            slots[3] = record->squads[4];
            slots[4] = 0xFF;
        } else {
            slots[4] = record->squads[4];
        }
        break;
    }
}

/* Scale the reference heading in turns for the projection below. */
static inline f32 reference_angle(MapUnit *unit, f64 factor)
{
    return (unit->angle + unit->angle) * factor;
}

/*
 * Return the follower's XZ distance from its projected position in units
 * of 0.8. Anchors and units outside a legion return zero. This query uses
 * the stored formation even when movement temporarily forces pattern 0.
 */
f32 map_unit_get_normalized_formation_error(Unit *unit)
{
    int indices[5];
    u8 members[5];
    int slot, position = 0;
    LegionRecord *group;
    u8 *member_row;
    FormationEntry *entry;
    MapUnit *reference;
    f64 factor;
    f32 x, z, weight;
    if (!(unit->flags & 0x40)) return 0.0f;
    if (unit->flags & 0x80) return 0.0f;
    group = &g_legion_records[func_0012E968(unit)];
    member_row = members;
    switch (group->formation) {
    case 1: case 2: case 3: case 4: case 5: case 6: case 7: case 8:
        members[0] = group->squads[0];
        members[1] = group->squads[1];
        members[2] = group->squads[2];
        members[3] = group->squads[3];
        members[4] = group->squads[4];
        break;
    case 0:
        members[0] = group->squads[0];
        members[2] = group->squads[2];
        if (members[2] == 255) {
            u8 second = group->squads[1];
            members[1] = 255;
            members[2] = second;
        } else members[1] = group->squads[1];
        members[3] = group->squads[3];
        if (members[3] == 255) {
            members[3] = group->squads[4];
            member_row[4] = 255;
        } else members[4] = group->squads[4];
        break;
    }
    /* Convert squad IDs to unit indices and locate the caller by pointer. */
    for (slot = 0; slot < 5; slot++) {
        if (members[slot] == 255) indices[slot] = -1;
        else {
            indices[slot] = map_unit_index_below_limit_or_minus_one(members[slot]);
            if ((void *)unit == (void *)g_map_unit_ptrs[indices[slot]]) position = slot;
        }
    }
    /*
     * The table chooses the reference slot, which can itself be a follower.
     * For scaled offsets F and L, the XZ shift is (C*F - S*L, -S*F - C*L),
     * where C and S are the two angle samples below.
     */
    entry = &D_801EACE0[group->formation][position];
    reference = g_map_unit_ptrs[indices[entry->reference]];
    factor = D_801EE830;
    weight = entry->forward * 0.8f;
    z = 0.0f;
    x = func_00020bf0(reference_angle(reference, factor)) * weight + z;
    z -= sinf(reference_angle(reference, factor)) * weight;
    weight = entry->sideways * 0.8f;
    x -= sinf(reference_angle(reference, factor)) * weight;
    z -= func_00020bf0(reference_angle(reference, factor)) * weight;
    return func_0002CB80(reference->pos[0] + x - unit->x, reference->pos[2] + z - unit->z) / 0.8f;
}

#define MAP_UNIT(p) ((MapUnit *)(p))
#define UNIT_MOVEMENT(p) ((UnitMovement *)(p))
#define LEGION_RECORD(p) ((LegionRecord *)(p))

/* === Follower facing and terrain checks === */

/*
 * Turn unit toward the anchor's heading. If owner has either 0xC000 bit or
 * unit has 0x10000, use displacement from the previous point when available.
 * The +0x88 countdown can retain the previous target while turning continues.
 */
/* The current direct caller passes four words. The second word is unused
 * by this complete body; its pointee/meaning remains outside this view. */
static void func_0012B1C4(RuntimeUnit *owner, void *unused, RuntimeUnit *unit, f32 *point)
{
    f32 previous = MAP_UNIT(unit)->target_angle;
    f32 dx, dz;
    f32 step;

    if ((MAP_UNIT(owner)->flags & 0xC000) != 0 ||
        (MAP_UNIT(unit)->flags & 0x00010000) != 0) {
        dx = MAP_UNIT(unit)->pos[0] - point[0];
        dz = MAP_UNIT(unit)->pos[2] - point[2];
        /* Headings are in turns. Positive X is zero and negative Z is a quarter turn. */
        if (dx == 0.0f) {
            if (dz > 0.0f)
                MAP_UNIT(unit)->target_angle = 0.75f;
            else if (dz < 0.0f)
                MAP_UNIT(unit)->target_angle = 0.25f;
        } else if (dz == 0.0f) {
            if (dx > 0.0f)
                MAP_UNIT(unit)->target_angle = 0.0f;
            else if (dx < 0.0f)
                MAP_UNIT(unit)->target_angle = 0.5f;
        } else {
            f32 value = (f32)(D_801EE840 -
                            (f64)func_0002d3e0(dz, dx) / D_801EE838);
            MAP_UNIT(unit)->target_angle = value;
            if (value < 0.0f) {
                do {
                    MAP_UNIT(unit)->target_angle += 1.0f;
                } while (MAP_UNIT(unit)->target_angle < 0.0f);
            }
            {
                /* Retail carries the positive accumulator; the negative
                 * loop above reloads the stored value on each iteration. */
                f32 rounded = MAP_UNIT(unit)->target_angle;
                if (rounded >= 1.0f) {
                    do {
                        rounded -= 1.0f;
                        MAP_UNIT(unit)->target_angle = rounded;
                    } while (rounded >= 1.0f);
                }
            }
        }

        if ((dx == 0.0f) & (dz == 0.0f))
            MAP_UNIT(unit)->target_angle = MAP_UNIT(owner)->angle;

        step = 1.0f;
        /*
         * Only a zero counter accepts the new heading. Reload 5 then,
         * or if a decremented nonzero counter falls outside 0 through 5.
         */
        if (MAP_UNIT(unit)->words_7c[3] != 0) {
            s32 remaining = (s32)MAP_UNIT(unit)->words_7c[3] - 1;
            MAP_UNIT(unit)->target_angle = previous;
            MAP_UNIT(unit)->words_7c[3] = remaining;
            /* Keep the signed guards separate: a combined range expression
             * makes KMC fold these into a different unsigned test. */
            if (remaining < 0) {
                MAP_UNIT(unit)->words_7c[3] = 5;
            } else if (remaining >= 6) {
                MAP_UNIT(unit)->words_7c[3] = 5;
            }
        } else {
            MAP_UNIT(unit)->words_7c[3] = 5;
        }
    } else {
        step = 1.0f;
        MAP_UNIT(unit)->target_angle = MAP_UNIT(owner)->angle;
    }
    func_00106CE0(&MAP_UNIT(unit)->angle, &MAP_UNIT(unit)->target_angle, step);
}

/*
 * Move current toward requested using the legion movement type in selector.
 * Try the reference unit (second), then the anchor (first) on rejection.
 * A nonzero bypass skips tile tests while retaining the bounds checks.
 *
 * Return 1 for a partial direct step, 2 on direct arrival, -1 for a
 * fallback step, -2 for holding position or 0 if the final point fails.
 * Only an accepted point replaces the three coordinates in current.
 */
/* The direct consumer supplies two unit pointers, a byte-valued selector,
 * two three-float points and a full word. It consumes signed status values.
 * Keep the selector as a word: this body performs no entry narrowing. */
static s32 map_unit_step_toward_target(RuntimeUnit *first, RuntimeUnit *second, s32 selector,
                 f32 *current, f32 *requested, s32 bypass)
{
    /* This cursor carries the real requested-point address first. After its
     * last use it carries the selector-byte address across the secondary calls;
     * splitting those phases made KMC rematerialize the latter address. */
    u8 *inputCursor = (u8 *)requested;
    f32 originalZ = current[2];
    f32 lowZ = D_801F0D9C;
    f32 deltaZ = originalZ - lowZ;
    f32 factor = 64.0f;
    /* Keep the real initial high-Z/span and later displacement phases in
     * these work scalars. Splitting them changed KMC's saved FP frontier. */
    f32 workZ = D_801F0DA4;
    f32 workX = workZ - lowZ;
    f32 gridZ = deltaZ * factor / workX;
    f32 originalX = current[0];
    f32 lowX = D_801F0D98;
    f32 deltaX = originalX - lowX;
    f32 highX = D_801F0DA0;
    f32 spanX = highX - lowX;
    f32 gridX = deltaX * factor / spanX;
    /*
     * Scale each axis to 64 cells, truncate, then combine row and column.
     * The bounds checks accept the high edge, which can map to 64 here.
     */
    s32 origin = ((s32)gridZ << 6) + (s32)gridX;
    f32 point[3];
    f32 x = ((f32 *)inputCursor)[0];
    f32 z;
    f32 primaryDistance;
    s32 status;
    s32 result;

    /* Reject only the original ordered less-than tests. An unordered
     * coordinate does not satisfy one of these comparisons. */
    if (x < D_801F0D98 || D_801F0DA0 < x ||
        requested[2] < D_801F0D9C || D_801F0DA4 < requested[2])
        goto try_reference;
    z = ((f32 *)inputCursor)[2];
    if (bypass == 0) {
        f32 cellZ = (z - lowZ) * 64.0f / (workZ - lowZ);
        f32 cellX = (x - lowX) * 64.0f / (highX - lowX);
        /*
         * Bank selector +0x33 picks the tile map. Each movement type
         * has 32 halfword costs, hence the 64 byte row stride.
         */
        u32 bankIndex = g_scenario_resource_containers[0x33];
        u8 *map = ((u8 **)g_scenario_resource_containers)[bankIndex];
        s32 index = ((s32)cellZ << 6) + (s32)cellX;
        u16 *row = &D_801F36D8[selector * 32];
        u8 cell = map[index];
        /* Reject a blocked tile or a forbidden transition from the original tile. */
        if (row[cell] == 0xFFFF || D_801EB520[map[origin]][cell] != 0)
            goto try_reference;
    }

    /*
     * Cap XZ displacement at 0.005 and resample height after stepping.
     * Within that distance copy the requested XYZ, including its height.
     */
    primaryDistance = func_0002CB80(x - originalX, z - originalZ);
    status = 2;
    if (0.005f < primaryDistance) {
        f32 newY;
        f32 inputX = ((f32 *)inputCursor)[0];
        f32 previousX = current[0];
        f32 previousZ = current[2];
        workX = (inputX - previousX) * 0.005f / primaryDistance;
        workZ = (((f32 *)inputCursor)[2] - previousZ) * 0.005f / primaryDistance;
        workX += previousX;
        workZ += previousZ;
        newY = func_000F315C(D_800E7AB9, workX, workZ);
        status = 1;
        point[0] = workX;
        point[1] = newY;
        point[2] = workZ;
    } else {
        point[0] = ((f32 *)inputCursor)[0];
        point[1] = ((f32 *)inputCursor)[1];
        point[2] = ((f32 *)inputCursor)[2];
    }
    /* Test the actual step too. It may land on a different tile from the goal. */
    {
        f32 boundPointX = point[0];
        if (boundPointX < D_801F0D98 || D_801F0DA0 < boundPointX ||
            point[2] < D_801F0D9C || D_801F0DA4 < point[2])
            goto try_reference;
        if (bypass == 0) {
            f32 cellZ = (point[2] - D_801F0D9C) * 64.0f / (D_801F0DA4 - D_801F0D9C);
            f32 cellX = (boundPointX - D_801F0D98) * 64.0f / (D_801F0DA0 - D_801F0D98);
            u32 bankIndex = g_scenario_resource_containers[0x33];
            u8 *map = ((u8 **)g_scenario_resource_containers)[bankIndex];
            s32 index = ((s32)cellZ << 6) + (s32)cellX;
            u16 *row = &D_801F36D8[selector * 32];
            u8 cell = map[index];
            if (row[cell] == 0xFFFF || D_801EB520[map[origin]][cell] != 0)
                goto try_reference;
        }
        current[0] = boundPointX;
    }
    /* Keep each complete real output arm explicit through allocation. KMC
     * merges their identical tails later, retaining the primary failure jump. */
    current += 1;
    current[0] = point[1];
    current[1] = point[2];
    return status;

try_reference:
    {
        f32 secondaryDistance, pointDistance;
        /*
         * Within 0.8 of the reference, try holding still. Farther away,
         * aim for an offset point and apply the same 0.005 step cap.
         */
        secondaryDistance = func_0002CB80(MAP_UNIT(second)->pos[0] - current[0],
                                MAP_UNIT(second)->pos[2] - current[2]);
        status = -2;
        if (0.8f < secondaryDistance) {
            f32 newY;
            f64 value = (f64)MAP_UNIT(second)->angle;
            f64 shifted = value - D_801EE848;
            f64 chosen;
            f32 turn;
            /* Subtract the angle offset only for a strictly positive result. */
            if (0.0 < shifted)
                chosen = shifted;
            else
                chosen = value + D_801EE848;
            turn = (f32)chosen;
            turn = (f32)((f64)(turn + turn) * D_801EE850);
            point[0] = func_00020bf0(turn) * 0.8f;
            point[2] = -(sinf(turn) * 0.8f);
            point[0] += MAP_UNIT(second)->pos[0];
            /* Assign the real Z component as the height argument. KMC then stores
             * its argument bits into the point in the call delay slot; a separate
             * statement stored from the FP scratch register before argument setup. */
            inputCursor = &D_800E7AB9;
            point[1] = func_000F315C(inputCursor[0], point[0],
                                     point[2] += MAP_UNIT(second)->pos[2]);
            pointDistance = func_0002CB80(point[0] - current[0], point[2] - current[2]);
            if (0.005f < pointDistance) {
                f32 inputX = point[0];
                f32 previousX = current[0];
                f32 previousZ = current[2];
                workX = (inputX - previousX) * 0.005f / pointDistance;
                workZ = (point[2] - previousZ) * 0.005f / pointDistance;
                workX += previousX;
                workZ += previousZ;
                newY = func_000F315C(inputCursor[0], workX, workZ);
                status = -1;
            } else {
                workX = point[0];
                workZ = point[2];
                newY = point[1];
                status = -1;
            }
            point[0] = workX;
            point[1] = newY;
            point[2] = workZ;
        } else {
            point[0] = current[0];
            point[2] = current[2];
            point[1] = current[1];
        }
        {
            f32 boundPointX = point[0];
            if (boundPointX < D_801F0D98 || D_801F0DA0 < boundPointX ||
                point[2] < D_801F0D9C || D_801F0DA4 < point[2])
                goto try_anchor;
            /* Test this fallback from the original tile as well. */
            if (bypass == 0) {
                f32 cellZ = (point[2] - D_801F0D9C) * 64.0f / (D_801F0DA4 - D_801F0D9C);
                f32 cellX = (boundPointX - D_801F0D98) * 64.0f / (D_801F0DA0 - D_801F0D98);
                u32 bankIndex = g_scenario_resource_containers[0x33];
                u8 *map = ((u8 **)g_scenario_resource_containers)[bankIndex];
                s32 index = ((s32)cellZ << 6) + (s32)cellX;
                u16 *row = &D_801F36D8[selector * 32];
                u8 cell = map[index];
                if (row[cell] == 0xFFFF || D_801EB520[map[origin]][cell] != 0)
                    goto try_anchor;
            }
            current[0] = boundPointX;
        }
        current += 1;
        current[0] = point[1];
        current[1] = point[2];
        return status;
    }

try_anchor:
    {
        f32 firstDistance;
        /*
         * Last resort uses the anchor itself beyond 0.8 and holds otherwise.
         * Only the map bounds can reject this candidate.
         */
        firstDistance = func_0002CB80(MAP_UNIT(first)->pos[0] - current[0],
                                MAP_UNIT(first)->pos[2] - current[2]);
        status = -2;
        if (0.8f < firstDistance) {
            f32 newY;
            if (0.005f < firstDistance) {
                f32 inputX = MAP_UNIT(first)->pos[0];
                f32 previousX = current[0];
                f32 previousZ = current[2];
                workX = (inputX - previousX) * 0.005f / firstDistance;
                workZ = (MAP_UNIT(first)->pos[2] - previousZ) * 0.005f / firstDistance;
                workX += previousX;
                workZ += previousZ;
                newY = func_000F315C(D_800E7AB9, workX, workZ);
                status = -1;
            } else {
                workX = MAP_UNIT(first)->pos[0];
                workZ = MAP_UNIT(first)->pos[2];
                newY = MAP_UNIT(first)->pos[1];
                status = -1;
            }
            point[0] = workX;
            point[1] = newY;
            point[2] = workZ;
        } else {
            point[0] = current[0];
            point[1] = current[1];
            point[2] = current[2];
        }
        if (point[0] < D_801F0D98 || D_801F0DA0 < point[0] ||
            point[2] < D_801F0D9C || D_801F0DA4 < point[2]) {
            result = 0;
        } else {
            current[0] = point[0];
            current += 1;
            current[0] = point[1];
            current[1] = point[2];
            result = status;
        }
    }
    /* One real result consumer preserves the final zero-exit pocket during
     * early jump optimization. Direct returns rotated it past publication. */
    return result;
}

/* === Formation update === */

/* Double the heading before applying the angle factor for each pass. */
static inline f32 member_angle(MapUnit *unit, f64 factor)
{
    f32 value = unit->angle;
    return (f32)((f64)(value + value) * factor);
}

/*
 * Project the reference slot's forward and lateral offsets in XZ, then
 * query the map for Y. Both passes use 0.8 as one spacing unit.
 */
/* Both passes retain four separate trig calls and the real record reload
 * between the two weights. The later pass's point is still published to
 * its local buffer and its height callback remains observable. */
#define formation_point(unit, entry, factor, scale, point, x, z, weight, heightSource) do { \
    f32 firstProduct, product; \
    (weight) = (entry)->forward * (scale); \
    firstProduct = func_00020bf0(member_angle((unit), (factor))) * (weight); \
    (z) = 0.0f; \
    (x) = firstProduct + (z); \
    product = sinf(member_angle((unit), (factor))) * (weight); \
    (weight) = (entry)->sideways * (scale); \
    (z) -= product; \
    (x) -= sinf(member_angle((unit), (factor))) * (weight); \
 \
    (z) -= func_00020bf0(member_angle((unit), (factor))) * (weight); \
 \
    (point)[0] = (unit)->pos[0] + (x); \
    (point)[2] = (unit)->pos[2] + (z); \
    (point)[1] = func_000F315C((heightSource)[0], (point)[0], (point)[2]); \
} while (0)
/* The later pass computes its first angle before the first weight. KMC
 * schedules this separately from the first pass; retain the real reloads. */
#define tail_formation_point(unit, entry, factor, scale, point, x, z, weight, heightSource) do { \
    f32 firstProduct, product, angle; \
    angle = member_angle((unit), (factor)); \
    (weight) = (entry)->forward * (scale); \
    firstProduct = func_00020bf0(angle) * (weight); \
    (z) = 0.0f; \
    (x) = firstProduct + (z); \
    angle = member_angle((unit), (factor)); \
    product = sinf(angle) * (weight); \
    (weight) = (entry)->sideways * (scale); \
    (z) -= product; \
    angle = member_angle((unit), (factor)); \
    (x) -= sinf(angle) * (weight); \
 \
    (z) -= func_00020bf0(member_angle((unit), (factor))) * (weight); \
 \
    (point)[0] = (unit)->pos[0] + (x); \
    (point)[2] = (unit)->pos[2] + (z); \
    (point)[1] = func_000F315C((heightSource)[0], (point)[0], (point)[2]); \
} while (0)

/* Return the 64 column cell index. The bounds pointer starts at low Z. */
static inline s32 point_index(f32 x, f32 z, u8 *bounds)
{
    f32 lowZ = ((f32 *)bounds)[0];
    f32 gridZ = (z - lowZ) * 64.0f / (((f32 *)bounds)[2] - lowZ);
    f32 lowX = ((f32 *)bounds)[-1];
    f32 gridX = (x - lowX) * 64.0f / (((f32 *)bounds)[1] - lowX);
    return ((s32)gridZ << 6) + (s32)gridX;
}

/* The retail tail retains bounds/64/map preparations after forming a point.
 * This trial reconstructs a discarded cell test; its historical body and
 * behavioral purpose remain uncertain. Double grid intermediates preserve
 * the observed KMC reload history: this whole query vanishes at late jump
 * deletion, after register allocation, leaving only its preparations. */
static inline s32 tail_point_index(f32 x, f32 z, u8 *bounds, f32 scale)
{
    f32 lowZ = ((f32 *)bounds)[0];
    f64 gridZ = (z - lowZ) * (f64)scale / (((f32 *)bounds)[2] - lowZ);
    f32 lowX = ((f32 *)bounds)[-1];
    f64 gridX = (x - lowX) * (f64)scale / (((f32 *)bounds)[1] - lowX);
    return ((s32)gridZ << 6) + (s32)gridX;
}

/*
 * Place the anchor at initialPoint and update occupied followers in group.
 * A zero initialized argument first puts every occupied unit at that point.
 * Followers with their own waypoint share the anchor's search gate in state.
 * The normal update also activates units and marks squad and legion deployed.
 */
/* The current caller passes a point, an eleven-byte group record, a state
 * pointer and an initialization word. Numeric fields and observed five-
 * entry strides preserve the existing group/formation interfaces. */
void map_unit_update_legion_movement(f32 *initialPoint, u8 *group, s32 *state, s32 initialized)
{
    s32 indices[5];
    f32 point[3];
    f32 previous[3];
    u8 members[5];
    MapUnit *leader = 0;
    MapUnit *other;
    /* One definition keeps this real range bound global for KMC reload;
     * a block-local literal instead receives a local FP register. */
    f32 rangeZero = 0.0f;
    f32 progress = 0.0f;
    f32 step = 0.0f;
    /* These real accumulators and weights are reused in both passes;
     * per-pass locals change KMC allocation. Macro arguments are locals. */
    f32 formationX, formationZ, formationWeight;
    s32 special;
    s32 bypass;
    s32 stationary = 0;
    u8 selected = 0;
    s32 initialFlags;
    s32 fillIndex;
    u8 *memberRow;
    s32 pass;
    s32 firstMode;
    u8 *firstBounds;
    u8 *tailBounds;
    MapUnit **tailUnits;
    f32 tailScale;
    f64 factor;
    s32 occupied;
    s32 *firstIndices, *secondIndices;
    union { FormationEntry *formation; MapUnit **units; } entryOrUnits;

    /*
     * Read the anchor through slot zero at +2. Flag 0x4000 overrides the
     * formation at +8 for the first pass without changing the stored byte.
     */
    initialFlags = (s32)g_map_unit_ptrs[
        map_unit_index_below_limit_or_minus_one(LEGION_RECORD(group)->squads[0])]->flags;
    initialFlags &= 0x4000;
    special = initialFlags != 0;
    if (special == 0)
        selected = LEGION_RECORD(group)->formation;
    memberRow = members;
    switch (selected) {
    case 1: case 2: case 3: case 4:
    case 5: case 6: case 7: case 8:

        members[0] = LEGION_RECORD(group)->squads[0];
        members[1] = LEGION_RECORD(group)->squads[1];
        members[2] = LEGION_RECORD(group)->squads[2];
        members[3] = LEGION_RECORD(group)->squads[3];
        members[4] = LEGION_RECORD(group)->squads[4];
        break;
    case 0:
        members[0] = LEGION_RECORD(group)->squads[0];
        members[2] = LEGION_RECORD(group)->squads[2];
        if (members[2] == 0xFF) {
            u8 secondMember = LEGION_RECORD(group)->squads[1];
            members[1] = 0xFF;
            members[2] = secondMember;
        } else {
            members[1] = LEGION_RECORD(group)->squads[1];
        }
        members[3] = LEGION_RECORD(group)->squads[3];
        if (members[3] == 0xFF) {
            members[3] = LEGION_RECORD(group)->squads[4];
            memberRow[4] = 0xFF;
        } else {
            members[4] = LEGION_RECORD(group)->squads[4];
        }
        break;
    }
    /* The original has no initialization branch for other selector
     * values; no new range guard or default member row is introduced. */
    for (fillIndex = 0; fillIndex < 5; ++fillIndex) {
        if (members[fillIndex] == 0xFF) {
            indices[fillIndex] = -1;
        } else {
            indices[fillIndex] = map_unit_index_below_limit_or_minus_one(members[fillIndex]);
            if (initialized == 0) {
                g_map_unit_ptrs[indices[fillIndex]]->pos[0] = initialPoint[0];
                g_map_unit_ptrs[indices[fillIndex]]->pos[1] = initialPoint[1];
                g_map_unit_ptrs[indices[fillIndex]]->pos[2] = initialPoint[2];
            }
        }
    }

    pass = 0;
    firstMode = selected;
    factor = D_801EE858;
    firstIndices = indices;
    firstBounds = (u8 *)&D_801F0D9C;
    do {
        /* Visit order and relative offsets come from separate tables. */
        s32 position = D_801EB118[firstMode][pass];
        MapUnit *unit;
        u32 flags;
        s32 comparison;
        bypass = 0;
        if (members[position] == 0xFF)
            continue;
        entryOrUnits.formation = &D_801EACE0[firstMode][position];
        unit = g_map_unit_ptrs[firstIndices[position]];
        if (position == 0) {
            /* Keep the actual coordinate loads in one multi-set local so
             * KMC does not delay the first load with its single-set boost. */
            f32 coordinate = initialPoint[0];
            RouteRecord *record;
            leader = unit;
            record = ((RouteRecord *)leader->runtime_a0[1]);
            leader->pos[0] = coordinate;
            coordinate = initialPoint[1];
            leader->pos[1] = coordinate;
            coordinate = initialPoint[2];
            leader->pos[2] = coordinate;
            /* Convert 0.8 world units to an increment of spline progress. */
            if (record != 0)
                step = stage_map_route_parameter_per_distance(record) * 0.8f;
        } else {
            /* Inherit movement from the entry's reference before testing this unit's orders. */
            other = g_map_unit_ptrs[firstIndices[entryOrUnits.formation->reference]];
            if (other->flags & 0x40000)
                unit->flags |= 0x40000;
            else
                unit->flags &= ~0x40000U;
            flags = unit->flags;
            /* Displacement takes priority over both waypoint travel and formation steps. */
            if (flags & 0x1000) {
                unit->flags = flags | 0x40000;
                map_unit_step_displacement((RuntimeUnit *)unit);
                continue;
            }
            previous[0] = unit->pos[0];
            previous[1] = unit->pos[1];
            previous[2] = unit->pos[2];
            flags = unit->flags;
            if (!(flags & 2)) {
                if (special != 0 && ((RouteRecord *)leader->runtime_a0[1]) != 0) {
                    RouteRecord *record;
                    /*
                     * Space slots 1 to 4 at +2, +1, -1 and -2 increments from
                     * the anchor. Fall back to the rotated offsets outside [0, 1).
                     */
                    switch (position) {
                    case 1: progress = ((RouteRecord *)leader->runtime_a0[1])->field1C + (step + step); break;
                    case 2: progress = ((RouteRecord *)leader->runtime_a0[1])->field1C + step; break;
                    case 3: progress = ((RouteRecord *)leader->runtime_a0[1])->field1C - step; break;
                    case 4: progress = ((RouteRecord *)leader->runtime_a0[1])->field1C - (step + step); break;
                    }
                    if ((rangeZero <= progress) & (progress < 1.0f)) {
                        record = ((RouteRecord *)leader->runtime_a0[1]);
                        stage_map_sample_xz_spline(progress, &point[0], &point[2], record->field08,
                            record->field00,
                            ((RouteRecord *)leader->runtime_a0[1])->field04,
                            ((RouteRecord *)leader->runtime_a0[1])->field0C,
                            ((RouteRecord *)leader->runtime_a0[1])->field10,
                            ((RouteRecord *)leader->runtime_a0[1])->field14);
                        point[1] = func_000F315C(D_800E7AB9, point[0], point[2]);
                        /*
                         * With both bits set, compare the old waypoint to the
                         * current position before queuing the new spline sample.
                         */
                        if ((leader->flags & 0xC000) == 0xC000) {
                            if (unit->waypoint_pos[0] != unit->pos[0] ||
                                unit->waypoint_pos[1] != unit->pos[1] ||
                                unit->waypoint_pos[2] != unit->pos[2]) {
                                /* One waypoint, cursor 1. Defer travel until a later pass. */
                                unit->field_20 = 1;
                                unit->word_24 = 1;
                                unit->flags |= 2;
                                unit->waypoint_pos[0] = point[0];
                                unit->waypoint_pos[1] = point[1];
                                unit->waypoint_pos[2] = point[2];
                                unit->words_58[0] = point_index(point[0], point[2], firstBounds);
                                continue;
                            }
                        } else {
                            /* Use the spline point without tile rejection in this branch. */
                            bypass = 1;
                        }
                    } else {
                        formation_point(other, entryOrUnits.formation, factor, 0.8f, point,
                                        formationX, formationZ, formationWeight, &D_800E7AB9);
                    }
                } else {
                    formation_point(other, entryOrUnits.formation, factor, 0.8f, point,
                                    formationX, formationZ, formationWeight, &D_800E7AB9);
                }
                {
                    /* Group byte +9 selects the terrain row for the whole formation. */
                    s32 result = map_unit_step_toward_target(
                        (RuntimeUnit *)g_map_unit_ptrs[indices[0]], (RuntimeUnit *)other,
                        LEGION_RECORD(group)->move_type, unit->pos, point, bypass);
                    /*
                     * Direct and fallback steps set moving. Direct arrival clears
                     * 0x10000 but preserves the inherited moving bit. Holds and
                     * rejected attempts clear moving.
                     */
                    if (result > 0) {
                        if (result == 1)
                            unit->flags |= 0x40000;
                        else {
                            comparison = 2;
                            if (result == comparison)
                                unit->flags &= ~0x10000U;
                        }
                    } else if (result == -1) {
                        unit->flags |= 0x40000;
                    } else {
                        unit->flags &= ~0x40000U;
                    }
                }
                func_0012B1C4((RuntimeUnit *)leader, (RuntimeUnit *)other, (RuntimeUnit *)unit, previous);
            } else {
                unit->flags = flags | 0x40000;
                func_0012D6FC((RuntimeUnit *)unit, LEGION_RECORD(group)->move_type, state);
            }
            /*
             * While 0x8000 is set, count only followers without pending travel.
             * Even a full 0.005 direct step is below this strict threshold.
             */
            if ((leader->flags & 0x8000) && !(unit->flags & 2)) {
                if (func_0002CB80(unit->pos[0] - previous[0],
                                  unit->pos[2] - previous[2]) < 0.010986328125f)
                    ++stationary;
            }
        }
        unit->map_cell = point_index(unit->pos[0], unit->pos[2], firstBounds);
        /*
         * On activation of a nonanchor, read the 18 byte ESET row at
         * node ID minus 4. IDs below 20 require kind 2 at byte 1.
         * Higher IDs skip that test. Both paths read successor byte 17
         * without evaluating conditions here. There is no lower bound check.
         */
        if (!(unit->flags & 0x81)) {
            u32 value = unit->eset_node_id;
            u32 check_row;
            if (value >= 20 || D_801F0EBF[(check_row = value - 4) * 18] == 2) {
                u32 row = value - 4;
                unit->eset_node_id = D_801F0ECF[row * 18];
            }
        }
        /* Displacement and newly queued spline waypoints skip these writes. */
        comparison = unit->flags;
        comparison |= 1;
        unit->flags = comparison;
        map_unit_set_squad_deployed_flag(unit);
        LEGION_RECORD(group)->flags |= 4;
    } while (++pass < 5);

    /*
     * Count occupied slots using the stored formation's visit order with
     * the first pass indices. The second projection uses D_801EAEFC and
     * resamples height without writing another unit position.
     */
    occupied = 0;
    pass = 0;
    secondIndices = indices;
    tailUnits = g_map_unit_ptrs;
    tailScale = 0.8f;
    factor = D_801EE860;
    progress = 64.0f;
    tailBounds = (u8 *)&D_801F0D9C;
    do {
        u8 mode = LEGION_RECORD(group)->formation;
        s32 position = D_801EB118[mode][pass];
        entryOrUnits.formation = &D_801EAEFC[mode][position];
        if (members[position] != 0xFF) {
            ++occupied;
            if (position == 0) {
                leader = tailUnits[indices[0]];
            } else {
                /* The bank byte is at 7AC3, ten bytes after the selector.
                 * This byte view does not establish a settings structure. */
                u8 *heightSelector = &D_800E7AB9;
                other = tailUnits[secondIndices[entryOrUnits.formation->reference]];
                tail_formation_point(other, entryOrUnits.formation, factor, tailScale, point,
                                formationX, formationZ, formationWeight, heightSelector);
                {
                    s32 index = tail_point_index(point[0], point[2], tailBounds, progress);
                    u8 *tailMap = g_scenario_resource_containers;
                    u32 bank = heightSelector[0x0A];
                    u8 *map = ((u8 **)tailMap)[bank];
                    if (map[index] != 0)
                        formationZ = point[2];
                }
            }
        }
        ++pass;
    } while (pass < 5);
    {
        u32 flags = leader->flags;
        /* With 0x8000 and 0x1000 both clear, decrement +0x88 down to zero. */
        if (!(flags & 0x8000)) {
            if (!(flags & 0x1000)) {
                s32 remaining = (s32)leader->words_7c[3] - 1;
                leader->words_7c[3] = remaining;
                if (remaining < 0)
                    leader->words_7c[3] = 0;
            }
        } else if (stationary == occupied - 1) {
            /* All occupied slots except the anchor passed the stationary test. */
            leader->flags = flags & ~0x8000U;
        }
    }
}

/* === Route progress and order completion === */

/* Convert a refreshed goal to a cell using the supplied scale of 64. */
static inline s32 scaled_point_index(f32 x, f32 z, u8 *bounds, f32 scale)
{
    f32 lowZ = ((f32 *)bounds)[0];
    f32 gridZ = (z - lowZ) * scale / (((f32 *)bounds)[2] - lowZ);
    f32 lowX = ((f32 *)bounds)[-1];
    f32 gridX = (x - lowX) * scale / (((f32 *)bounds)[1] - lowX);
    s32 row = (s32)gridZ;
    s32 column = (s32)gridX;
    return (row << 6) + column;
}

/*
 * Advance one leg using selector for height. In anchor mode (0), context
 * is the occupied squad count N. Scale the terrain sample by 10 / (11 - N)
 * and cap the result at 30. Deferred followers substitute fixed amounts.
 * Both paths multiply their base advance by (35 - amount) / 100.
 * A turn can undo the advance. Arrival releases the path and handles orders.
 */
/* func_0012D6FC and map_unit_update_legion_anchor_movement pass four words.
 * Their byte selectors reach the height callback but do not establish a
 * narrow parameter. No residual interpolation or cleanup registers are inputs. */
static void func_0012C788(s32 selector, RuntimeUnit *unit, s32 context, s32 mode)
{
    f32 point[2];
    s32 finished = 0;
    RouteRecord *record = UNIT_MOVEMENT(unit)->route;
    f32 oldX = MAP_UNIT(unit)->pos[0];
    f32 oldZ = MAP_UNIT(unit)->pos[2];
    f32 oldY = MAP_UNIT(unit)->pos[1];
    f32 oldProgress = 0.0f;
    f32 dx, dz;
    f32 amount;

    if (record != 0) {
        /*
         * Sample the old progress first. Completion uses the incremented
         * value, so crossing 1 does not force a new sample at the endpoint.
         */
        oldProgress = record->field1C;
        func_0011AB74(oldProgress, unit, &point[0], &point[1]);
        {
            f32 height = func_000F315C(selector, point[0], point[1]);
            f32 x = point[0];
            f32 z = point[1];
            MAP_UNIT(unit)->pos[1] = height;
            /*
             * func_00106E48 indexes the unit's own movement row. Costs
             * 1 to 15 give twice D_801E862C[cost], otherwise 4.0.
             */
            amount = func_00106E48(unit,
                MAP_UNIT(unit)->pos[0] = x,
                MAP_UNIT(unit)->pos[2] = z);
        }
        /* Use the live count here. LegionRecord.field_0A is not read. */
        if (mode == 0)
            amount *= 10.0f / (11.0f - (f32)context);
        else
            amount = 0.9f;
        if (30.0f < amount)
            amount = 30.0f;
        /*
         * The route builder sets field18 to (0.01 / d) * 45 / 3840,
         * where d is the XZ distance from the start to the 0.01 sample.
         */
        record->field1C += record->field18 * (35.0f - amount) / 100.0f;
        if (1.0f <= record->field1C)
            finished = 1;
    } else {
        f32 distance;
        f32 minimumStep;
        union { u32 word; f32 value; } nextZ;
        /* No spline. Convert the one based cursor at +0x24 to a waypoint index. */
        dx = UNIT_MOVEMENT(unit)->goals[UNIT_MOVEMENT(unit)->waypoint_cursor - 1].x - oldX;
        dz = UNIT_MOVEMENT(unit)->goals[UNIT_MOVEMENT(unit)->waypoint_cursor - 1].z - oldZ;
        distance = func_0002CB80(dx, dz);
        /*
         * The full 3/256 is the arrival radius. Only steps outside that
         * radius use the movement rate multiplier. Followers use 0.7 here and
         * 0.9 on the spline path.
         */
        minimumStep = 0.01171875f;
        amount = func_00106E48(unit, MAP_UNIT(unit)->pos[0], MAP_UNIT(unit)->pos[2]);
        if (mode == 0)
            amount *= 10.0f / (11.0f - (f32)context);
        else
            amount = 0.7f;
        if (30.0f < amount)
            amount = 30.0f;
        if (minimumStep < distance) {
            f32 step = (minimumStep / distance) * (35.0f - amount) / 100.0f;
            dx *= step;
            dz *= step;
            MAP_UNIT(unit)->pos[0] += dx;
            nextZ.value = MAP_UNIT(unit)->pos[2] + dz;
            MAP_UNIT(unit)->pos[1] = func_000F315C(selector, MAP_UNIT(unit)->pos[0],
                MAP_UNIT(unit)->pos[2] = nextZ.value);
        } else {
            MAP_UNIT(unit)->pos[0] = UNIT_MOVEMENT(unit)->goals[UNIT_MOVEMENT(unit)->waypoint_cursor - 1].x;
            nextZ.value = UNIT_MOVEMENT(unit)->goals[UNIT_MOVEMENT(unit)->waypoint_cursor - 1].z;
            MAP_UNIT(unit)->pos[1] = func_000F315C(selector, MAP_UNIT(unit)->pos[0],
                MAP_UNIT(unit)->pos[2] = nextZ.value);
            finished = 1;
        }
    }
    /* Derive a heading from actual XZ displacement and wrap it to one turn. */
    dx = MAP_UNIT(unit)->pos[0] - oldX;
    dz = MAP_UNIT(unit)->pos[2] - oldZ;
    if (dx == 0.0f) {
        if (0.0f < dz)
            MAP_UNIT(unit)->target_angle = 0.75f;
        else if (dz < 0.0f)
            MAP_UNIT(unit)->target_angle = 0.25f;
    } else if (dz == 0.0f) {
        if (0.0f < dx)
            MAP_UNIT(unit)->target_angle = 0.0f;
        else if (dx < 0.0f)
            MAP_UNIT(unit)->target_angle = 0.5f;
    } else {
        MAP_UNIT(unit)->target_angle = (f32)(D_801EE870 - (f64)func_0002d3e0(dz, dx) / D_801EE868);
        while (MAP_UNIT(unit)->target_angle < 0.0f)
            MAP_UNIT(unit)->target_angle += 1.0f;
        while (1.0f <= MAP_UNIT(unit)->target_angle)
            MAP_UNIT(unit)->target_angle -= 1.0f;
    }
    /*
     * The turn helper scales its step by 0.033333335. More occupied
     * squads reduce the anchor's step. Followers pass a fixed 0.5.
     */
    if (mode == 0)
        func_00106CE0(&MAP_UNIT(unit)->angle, &MAP_UNIT(unit)->target_angle,
            (f32)(6 - context) * 0.1f);
    else
        func_00106CE0(&MAP_UNIT(unit)->angle, &MAP_UNIT(unit)->target_angle, 0.5f);
    /* Keep the turn but roll back XYZ, progress and completion until aligned. */
    if (MAP_UNIT(unit)->angle != MAP_UNIT(unit)->target_angle) {
        MAP_UNIT(unit)->pos[0] = oldX;
        MAP_UNIT(unit)->pos[2] = oldZ;
        MAP_UNIT(unit)->pos[1] = oldY;
        if (record != 0)
            record->field1C = oldProgress;
        finished = 0;
    }
    if (finished != 0) {
        resource_free((void *)MAP_UNIT(unit)->runtime_68);
        MAP_UNIT(unit)->runtime_68 = 0;
        resource_free(UNIT_MOVEMENT(unit)->search);
        UNIT_MOVEMENT(unit)->search = 0;
        func_0011B344(unit);
        /*
         * With 0x04 set and 0x200 clear, revalidate the tracked index at
         * +0x80 against the list at +0xA8 before completing this leg.
         */
        if ((MAP_UNIT(unit)->flags & 0x204) == 4) {
            s32 *list = UNIT_MOVEMENT(unit)->targets;
            MapUnit *target = g_map_unit_ptrs[(s32)MAP_UNIT(unit)->words_7c[1]];
            s32 noIdMatch = 1;
            u32 failedFlags;
            s32 candidate;
            if (list != 0 && *list != -1) {
                u8 *bounds = (u8 *)&D_801F0D9C;
                f32 scale = 64.0f;
                candidate = 0;
                do {
                    if (list[candidate] == (s32)MAP_UNIT(unit)->words_7c[1]) {
                        /* Require active, wakeable and the additional 0x20 bit. */
                        if ((target->flags & 0x31) == 0x31) {
                            s32 last;
                            /* Refresh the last goal even when finishing an earlier leg. */
                            UNIT_MOVEMENT(unit)->goals[UNIT_MOVEMENT(unit)->waypoint_count - 1].x = target->pos[0];
                            UNIT_MOVEMENT(unit)->goals[UNIT_MOVEMENT(unit)->waypoint_count - 1].z = target->pos[2];
                            UNIT_MOVEMENT(unit)->goals[UNIT_MOVEMENT(unit)->waypoint_count - 1].y = target->pos[1];
                            last = UNIT_MOVEMENT(unit)->waypoint_count;
                            UNIT_MOVEMENT(unit)->cells[last - 1] = scaled_point_index(
                                UNIT_MOVEMENT(unit)->goals[last - 1].x,
                                UNIT_MOVEMENT(unit)->goals[last - 1].z, bounds, scale);
                            func_00106F34(unit);
                            if (UNIT_MOVEMENT(unit)->waypoint_cursor != UNIT_MOVEMENT(unit)->waypoint_count)
                                ++UNIT_MOVEMENT(unit)->waypoint_cursor;
                            return;
                        }
                        /* Successful masks return above; this value is
                         * observed only on search fallthrough. Keep the clear
                         * out of the mask calculation during allocation. */
                        noIdMatch = 0;
                    }
                    ++candidate;
                    list = UNIT_MOVEMENT(unit)->targets;
                } while (list[candidate] != -1);
            }
            /* Keep the two evidenced failure paths distinct through register
             * allocation. Late cross-jumping merges these equal flags loads,
             * retaining retail no-ID preparations with one executed read. */
            if (noIdMatch)
                failedFlags = MAP_UNIT(unit)->flags;
            else
                failedFlags = MAP_UNIT(unit)->flags;
            /*
             * Signal a lost target to the player. End travel immediately
             * on the last leg, otherwise drop the final tracked waypoint.
             */
            if (failedFlags & 8)
                MAP_UNIT(unit)->word_78 |= 2;
            MAP_UNIT(unit)->flags &= ~4U;
            MAP_UNIT(unit)->flags &= ~0x200U;
            if (UNIT_MOVEMENT(unit)->waypoint_cursor == UNIT_MOVEMENT(unit)->waypoint_count) {
                MAP_UNIT(unit)->flags &= ~2U;
                UNIT_MOVEMENT(unit)->waypoint_count = 0;
                MAP_UNIT(unit)->word_6c = 0;
                if (!(MAP_UNIT(unit)->flags & 8) && !(UNIT_MOVEMENT(unit)->mode_bits & 0x00FFFF00)) {
                    MAP_UNIT(unit)->flags |= 0x800000;
                    MAP_UNIT(unit)->dest_pos[0] = MAP_UNIT(unit)->pos[0];
                    MAP_UNIT(unit)->dest_pos[1] = MAP_UNIT(unit)->pos[1];
                    MAP_UNIT(unit)->dest_pos[2] = MAP_UNIT(unit)->pos[2];
                    MAP_UNIT(unit)->home_tile = MAP_UNIT(unit)->map_cell;
                }
                return;
            }
            --UNIT_MOVEMENT(unit)->waypoint_count;
        }
        /* Intermediate arrival moves the cursor forward and leaves travel pending. */
        if (UNIT_MOVEMENT(unit)->waypoint_cursor != UNIT_MOVEMENT(unit)->waypoint_count) {
            ++UNIT_MOVEMENT(unit)->waypoint_cursor;
            MAP_UNIT(unit)->word_6c = 1;
            return;
        }
        {
            u32 flags = MAP_UNIT(unit)->flags;
            u32 cleared = flags;
            UNIT_MOVEMENT(unit)->waypoint_count = 0;
            MAP_UNIT(unit)->word_6c = 0;
            cleared &= ~4U;
            cleared &= ~0x200U;
            cleared &= ~2U;
            cleared &= ~0x40000U;
            MAP_UNIT(unit)->flags = cleared;
            /* The masks above preserve bit 8. Its known-clear snapshot
             * enters the actual clear body directly; other paths recheck. */
            if (mode == 0 && !(flags & 8))
                goto clear_completion_fields;
            if (mode == 0 && !(MAP_UNIT(unit)->word_78 & 2)) {
                /*
                 * A player anchor without a lost target request can
                 * consume one final facing in eighths of a turn. Reuse
                 * 0x02 to turn in place after the waypoint count reaches zero.
                 */
                u8 value = MAP_UNIT(unit)->bytes_b4[1];
                if (value != 0xFF) {
                    MAP_UNIT(unit)->bytes_b4[1] = 0xFF;
                    MAP_UNIT(unit)->flags |= 2;
                    MAP_UNIT(unit)->target_angle = (f32)value / 8.0f;
                }
                /* A stored destination suppresses the usual arrival request. */
                MAP_UNIT(unit)->word_78 |= 1;
                if (MAP_UNIT(unit)->flags & 0x800000)
                    MAP_UNIT(unit)->word_78 &= ~1U;
            } else if (!(MAP_UNIT(unit)->flags & 8)) {
clear_completion_fields:
                if (MAP_UNIT(unit)->bytes_90[1] != 0)
                    MAP_UNIT(unit)->bytes_90[1] = 0;
                /* When both order bytes are clear, save this point as the destination. */
                if (!(UNIT_MOVEMENT(unit)->mode_bits & 0x00FFFF00)) {
                    MAP_UNIT(unit)->flags |= 0x800000;
                    MAP_UNIT(unit)->dest_pos[0] = MAP_UNIT(unit)->pos[0];
                    MAP_UNIT(unit)->dest_pos[1] = MAP_UNIT(unit)->pos[1];
                    MAP_UNIT(unit)->dest_pos[2] = MAP_UNIT(unit)->pos[2];
                    MAP_UNIT(unit)->home_tile = MAP_UNIT(unit)->map_cell;
                }
            }
        }
        /* A nearby eligible site can replace arrival request 0x01 with 0x40. */
        func_00131828(unit);
    } else if (((MAP_UNIT(unit)->flags & 0x204) == 4 && UNIT_MOVEMENT(unit)->waypoint_cursor == UNIT_MOVEMENT(unit)->waypoint_count) ||
               (MAP_UNIT(unit)->bytes_90[1] == 1 && (s32)MAP_UNIT(unit)->words_7c[2] != -1)) {
        /*
         * Refresh a tracked final goal or an active pursuit on underflow.
         * A reload of 90 takes 91 decrements. Larger values clamp first.
         */
        u32 value = MAP_UNIT(unit)->words_7c[4];
        if (value >= 0x5B) {
            MAP_UNIT(unit)->words_7c[4] = 0x5A;
        } else {
            s32 remaining = value - 1;
            MAP_UNIT(unit)->words_7c[4] = remaining;
            if (remaining < 0) {
                s32 index;
                MAP_UNIT(unit)->words_7c[4] = 0x5A;
                func_001072B8(unit);
                /* The height selector is dead here; this later phase uses
                 * the same local word for its actual goal slot. */
                /*
                 * Pursuit writes destination and home cell via index 3.
                 * Final waypoint tracking takes precedence and uses +0x80.
                 */
                selector = 3;
                if ((MAP_UNIT(unit)->flags & 0x204) == 4 && UNIT_MOVEMENT(unit)->waypoint_cursor == UNIT_MOVEMENT(unit)->waypoint_count) {
                    index = (s32)MAP_UNIT(unit)->words_7c[1];
                    selector = UNIT_MOVEMENT(unit)->waypoint_cursor - 1;
                } else {
                    index = (s32)MAP_UNIT(unit)->words_7c[2];
                }
                if (map_unit_is_valid_listed_target(unit, index)) {
                    UNIT_MOVEMENT(unit)->goals[selector].x = g_map_unit_ptrs[index]->pos[0];
                    UNIT_MOVEMENT(unit)->goals[selector].y = g_map_unit_ptrs[index]->pos[1];
                    UNIT_MOVEMENT(unit)->goals[selector].z = g_map_unit_ptrs[index]->pos[2];
                    UNIT_MOVEMENT(unit)->cells[selector] = g_map_unit_ptrs[index]->map_cell;
                } else if ((MAP_UNIT(unit)->flags & 0x204) != 4 || UNIT_MOVEMENT(unit)->waypoint_cursor != UNIT_MOVEMENT(unit)->waypoint_count) {
                    /* Drop the pursuit index when its target leaves the valid list. */
                    MAP_UNIT(unit)->words_7c[2] = (u32)-1;
                }
            }
        }
    }
}

/* === Path search for anchors and followers === */

static inline void allocate_search_buffers(MovementAux *aux)
{
    /*
     * Allocate visited flags, costs, predecessors and queue
     * entries at 1, 4, 4 and 12 bytes per cell respectively.
     * Each block keeps KMC from loading the next dimensions before the store.
     */
    do {
        aux->visited = resource_alloc(D_801F0DA8 * D_801F0DAC);
    } while (0);
    do {
        aux->costs = resource_alloc(D_801F0DA8 * (D_801F0DAC << 2));
    } while (0);
    do {
        aux->predecessors = resource_alloc(D_801F0DA8 * (D_801F0DAC << 2));
    } while (0);
    {
        s32 height = D_801F0DAC;
        s32 width = D_801F0DA8;
        height *= sizeof(MovementQueueEntry);
        aux->queue = resource_alloc(width * height);
    }
    aux->avoidance_mask = 0;
    aux->search_active = 0;
    aux->current_cell = 0;
}

/*
 * Return the pursuit home cell for order 1 with a target at +0x84.
 * Otherwise the one based cursor selects a cell starting at +0x58.
 */
static inline s32 current_goal(RuntimeUnit *unit)
{
    if (MAP_UNIT(unit)->bytes_90[1] == 1 && (s32)MAP_UNIT(unit)->words_7c[2] != -1)
        return MAP_UNIT(unit)->home_tile;
    return UNIT_MOVEMENT(unit)->cells[UNIT_MOVEMENT(unit)->waypoint_cursor - 1];
}

/*
 * Update an anchor with the legion's movement type in selector and its
 * occupied count in context. A search can start or resume only when *state
 * is zero. Dispatch sets it to one and returns. An existing cell list can
 * advance independently of that gate.
 */
void map_unit_update_legion_anchor_movement(RuntimeUnit *unit, u8 selector, s32 *state, s32 context)
{
    u32 clearMask = ~0x40000U;
    u32 originalFlags = MAP_UNIT(unit)->flags;
    u32 clearedFlags = originalFlags & clearMask;
    MovementAux *aux;
    MovementAux *current;
    MAP_UNIT(unit)->flags = clearedFlags;

    if (originalFlags & 0x1000) {
        MAP_UNIT(unit)->flags = clearedFlags | 0x40000;
        map_unit_step_displacement(unit);
        return;
    }
    /*
     * With no waypoints, turn in place using the reciprocal of the
     * current count. Clear moving and 0x02 together after alignment.
     */
    if (UNIT_MOVEMENT(unit)->waypoint_count == 0) {
        u32 flags;
        MAP_UNIT(unit)->flags = clearedFlags | 0x40000;
        func_00106CE0(&MAP_UNIT(unit)->angle, &MAP_UNIT(unit)->target_angle,
                     1.0f / (f32)map_unit_count_legion_squads(unit));
        if (MAP_UNIT(unit)->angle == MAP_UNIT(unit)->target_angle) {
            flags = MAP_UNIT(unit)->flags;
            flags &= clearMask;
            flags &= ~2U;
            MAP_UNIT(unit)->flags = flags;
        }
        return;
    }
    /* The high nibble 0x10 delays travel while the following byte is nonzero. */
    if ((MAP_UNIT(unit)->bytes_b8[0] & 0xF0) == 0x10 &&
        MAP_UNIT(unit)->bytes_b8[1] != 0)
        return;

    current = UNIT_MOVEMENT(unit)->search;
    MAP_UNIT(unit)->flags = clearedFlags | 0x40000;
    if (current == 0) {
        if (*state != 0)
            return;
        aux = UNIT_MOVEMENT(unit)->search = resource_alloc(sizeof(*aux));
        if (aux != 0) {
            aux->start_cell = MAP_UNIT(unit)->map_cell;
            aux->goal_cell = current_goal(unit);
            /* The search includes rows and columns 0 through 63. */
            aux->max_x = 0x3F;
            aux->max_y = 0x3F;
            aux->min_x = 0;
            aux->min_y = 0;
            aux->bounds = &D_801F0D98;
            allocate_search_buffers(aux);
        }
        {
            u32 row = selector;
            u32 bank;
            /*
             * Publish the legion cost row and tile map for func_00107E38.
             * Its ordinary neighbor checks reject 0xFFFF and nonzero
             * transitions. The goal bypasses those two tests with base cost 1.
             */
            row *= sizeof(u16[32]);
            bank = g_scenario_resource_containers[0x33];
            D_801F0DB4 = (u16 *)((u32)D_801F36D8 + row);
            D_801F0DB0 = *(u8 **)(g_scenario_resource_containers + bank * sizeof(u8 *));
        }
        if (aux == 0 || aux->visited == 0 || aux->costs == 0 ||
            aux->predecessors == 0 || aux->queue == 0) {
            /* Release any partial allocation before clearing the unit's +0xA0 pointer. */
            if (aux != 0) {
                if (aux->visited != 0) {
                    resource_free(aux->visited);
                    aux->visited = 0;
                }
                if (aux->costs != 0) {
                    resource_free(aux->costs);
                    aux->costs = 0;
                }
                if (aux->predecessors != 0) {
                    resource_free(aux->predecessors);
                    aux->predecessors = 0;
                }
                if (aux->queue != 0) {
                    resource_free(aux->queue);
                    aux->queue = 0;
                }
            }
            current = UNIT_MOVEMENT(unit)->search;
            if (current != 0) {
                resource_free(current);
                UNIT_MOVEMENT(unit)->search = 0;
            }
            return;
        }
        current = UNIT_MOVEMENT(unit)->search;
        func_00107E38(current);
        *state = 1;
        return;
    }
    /*
     * A nonzero +0x28 resumes a search. Both reaching the goal and
     * exhausting the queue clear it, so a finished search can still miss.
     */
    if (current->search_active != 0) {
        if (*state != 0)
            return;
        func_00107E38(current);
        *state = 1;
        return;
    }
    if ((void *)MAP_UNIT(unit)->runtime_68 != 0) {
        func_0012C788(D_800E7AB9, unit, context, 0);
        return;
    }

    aux = current;
    /*
     * An unvisited pursuit goal can drop the pursuit index. An unvisited
     * tracked final waypoint instead copies the target's latest position.
     * Both retries discard the old path and set the delay byte to 2.
     */
    if (MAP_UNIT(unit)->bytes_90[1] == 1 && (s32)MAP_UNIT(unit)->words_7c[2] != -1) {
        if (aux->visited[MAP_UNIT(unit)->home_tile] == 0) {
            if ((MAP_UNIT(unit)->bytes_b8[0] & 0xF0) != 0x10) {
                MAP_UNIT(unit)->bytes_b8[0] = 0x10;
                MAP_UNIT(unit)->bytes_b8[1] = 2;
                func_001072B8(unit);
                MAP_UNIT(unit)->words_7c[2] = (u32)-1;
            }
        }
    } else if ((MAP_UNIT(unit)->flags & 0x204) == 4) {
        /* This volatile view keeps the observed byte read before the word
         * read. It adds no access and asserts no original qualifier or
         * concurrent access policy. */
        u8 expectedCount = ((volatile UnitMovement *)unit)->waypoint_count;
        s32 index = UNIT_MOVEMENT(unit)->waypoint_cursor;
        if (index == expectedCount &&
            aux->visited[UNIT_MOVEMENT(unit)->cells[index - 1]] == 0) {
            if ((MAP_UNIT(unit)->bytes_b8[0] & 0xF0) != 0x10) {
                s32 position;
                MapUnit **slot;
                MAP_UNIT(unit)->bytes_b8[0] = 0x10;
                MAP_UNIT(unit)->bytes_b8[1] = 2;
                func_001072B8(unit);
                position = UNIT_MOVEMENT(unit)->waypoint_cursor - 1;
                slot = &g_map_unit_ptrs[(s32)MAP_UNIT(unit)->words_7c[1]];
                UNIT_MOVEMENT(unit)->goals[position].x = (*slot)->pos[0];
                UNIT_MOVEMENT(unit)->goals[position].y = (*slot)->pos[1];
                UNIT_MOVEMENT(unit)->goals[position].z = (*slot)->pos[2];
                UNIT_MOVEMENT(unit)->cells[position] = (*slot)->map_cell;
            }
        }
    }
    if ((MAP_UNIT(unit)->bytes_b8[0] & 0xF0) == 0x10 &&
        MAP_UNIT(unit)->bytes_b8[1] != 0)
        return;
    {
        /*
         * Walk predecessors to build the cell list at +0x68. Release the four
         * work buffers only on success. func_0011AECC needs at least three
         * cells to build a spline, so short paths use the direct step.
         */
        s32 *list;
        if (MAP_UNIT(unit)->bytes_90[1] == 1 && (s32)MAP_UNIT(unit)->words_7c[2] != -1)
            list = func_00107D60(MAP_UNIT(unit)->map_cell, MAP_UNIT(unit)->home_tile,
                                aux->predecessors);
        else
            list = func_00107D60(MAP_UNIT(unit)->map_cell,
                                UNIT_MOVEMENT(unit)->cells[UNIT_MOVEMENT(unit)->waypoint_cursor - 1],
                                aux->predecessors);
        if (list != 0) {
            MAP_UNIT(unit)->runtime_68 = (u32)list;
            resource_free(aux->visited);
            aux->visited = 0;
            resource_free(aux->costs);
            aux->costs = 0;
            resource_free(aux->predecessors);
            aux->predecessors = 0;
            resource_free(aux->queue);
            aux->queue = 0;
            func_0011AECC(unit);
            MAP_UNIT(unit)->word_6c = 1;
        }
    }
    return;

}

/*
 * Advance a follower's deferred waypoint with the legion terrain selector.
 * Use the same search gate and scratch layout as the anchor. The goal is
 * always the indexed waypoint cell here, with no pursuit home override.
 */
static void func_0012D6FC(RuntimeUnit *unit, u8 selector, s32 *state)
{
    /* This pointer is shared by allocation and completed-route cleanup,
     * matching the original saved-pointer lifetime. */
    MovementAux *aux;
    MovementAux *current = UNIT_MOVEMENT(unit)->search;

    if (current == 0) {
        if (*state == 0) {
            aux = UNIT_MOVEMENT(unit)->search = resource_alloc(sizeof(*aux));
            if (aux != 0) {
                s32 goal_cell;
                aux->start_cell = MAP_UNIT(unit)->map_cell;
                goal_cell = UNIT_MOVEMENT(unit)->cells[UNIT_MOVEMENT(unit)->waypoint_cursor - 1];
                aux->max_x = 0x3F;
                aux->max_y = 0x3F;
                aux->min_x = 0;
                aux->min_y = 0;
                aux->bounds = &D_801F0D98;
                aux->goal_cell = goal_cell;
                allocate_search_buffers(aux);
            }
            {
                u32 row = selector;
                u32 bank_index;
                row *= sizeof(u16[32]);
                bank_index = g_scenario_resource_containers[0x33];
                D_801F0DB4 = (u16 *)((u32)D_801F36D8 + row);
                /* Keep the four-byte scale as multiplication: KMC CSE then
                 * shares the selector/address base. A shift splits it. */
                D_801F0DB0 = *(u8 **)(g_scenario_resource_containers + bank_index * sizeof(u8 *));
            }

            if (aux == 0 || aux->visited == 0 || aux->costs == 0 ||
                aux->predecessors == 0 || aux->queue == 0) {
                if (aux != 0) {
                    if (aux->visited != 0) {
                        resource_free(aux->visited);
                        aux->visited = 0;
                    }
                    if (aux->costs != 0) {
                        resource_free(aux->costs);
                        aux->costs = 0;
                    }
                    if (aux->predecessors != 0) {
                        resource_free(aux->predecessors);
                        aux->predecessors = 0;
                    }
                    if (aux->queue != 0) {
                        resource_free(aux->queue);
                        aux->queue = 0;
                    }
                }
                if (UNIT_MOVEMENT(unit)->search != 0) {
                    resource_free(UNIT_MOVEMENT(unit)->search);
                    UNIT_MOVEMENT(unit)->search = 0;
                }
                return;
            }
            current = UNIT_MOVEMENT(unit)->search;
            func_00107E38(current);
            *state = 1;
        }
    } else if (current->search_active != 0) {
        if (*state == 0) {
            /* Consume the shared search opportunity even if the search finishes now. */
            func_00107E38(current);
            *state = 1;
        }
    } else if ((void *)MAP_UNIT(unit)->runtime_68 != 0) {
        /* Mode 1 selects fixed travel amounts and turn step regardless of context. */
        func_0012C788(D_800E7AB9, unit, 5, 1);
    } else {
        s32 *result;
        aux = current;
        result = func_00107D60(MAP_UNIT(unit)->map_cell,
                                  UNIT_MOVEMENT(unit)->cells[UNIT_MOVEMENT(unit)->waypoint_cursor - 1],
                                  aux->predecessors);
        if (result != 0) {
            /* Keep the cell list and release the work buffers before building a route. */
            MAP_UNIT(unit)->runtime_68 = (u32)result;
            resource_free(aux->visited);
            aux->visited = 0;
            resource_free(aux->costs);
            aux->costs = 0;
            resource_free(aux->predecessors);
            aux->predecessors = 0;
            resource_free(aux->queue);
            aux->queue = 0;
            func_0011AECC(unit);
            MAP_UNIT(unit)->word_6c = 1;
        }
    }
}
