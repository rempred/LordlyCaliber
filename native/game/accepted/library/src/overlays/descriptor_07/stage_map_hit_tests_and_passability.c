/*
 * Stage map picking compares projected sites and units with a screen point
 * in pixels. Waypoint placement also tests a world XZ position for the
 * selected MapUnit in g_map_unit_ptrs.
 *
 * For picking changes, compare both radii here with the last point test in
 * func_00108AA0. For terrain changes, check the region policy, the explicit
 * tile exclusions and the 32 costs per movement type in D_801F36D8.
 *
 * Travel speed samples the unit's actual movement row in func_00106E48.
 * Costs 1 through 15 give an amount of twice D_801E862C[cost], otherwise
 * 4. In func_00125460 the factor (35 minus amount) / 100 scales spline
 * progress and the straight step of 0.01171875. A straight segment within
 * that unscaled step snaps to its endpoint. In mode 0 of func_0012C788
 * the legion amount first scales by 10 / (11 minus occupied squad count)
 * and caps at 30.
 */

#include "common/types.h"
#include "game/stage_map_camera_pointer.h"
#include "game/camera_f63_view.h"
#include "game/map_unit.h"
#include "game/ovl03_terrain_height.h"

extern u8 D_800E7AC5;
extern u8 D_800E7AB9;
extern s32 D_801F1070;
extern s32 D_801F3658;
extern float *D_801F0D28;
extern float D_801F0DC8[];
extern f32 D_801F0DD0;
extern struct {
    u8 pad[0x29];
    u8 b29;
    u8 pad2A[6];
    u8 b30;
    u8 b31;
    u8 b32;
    u8 b33;
    u8 b34;
    u8 b35;
} g_scenario_resource_containers;
extern float D_801F0D98;
extern float D_801F0D9C;
extern float D_801F0DA0;
extern float D_801F0DA4;
extern s32 D_801F0DA8;
extern s32 D_801F0DAC;
extern u8 D_800E7AC3;
extern u8 D_8018F481;
extern u8 *D_801F361C;
extern u16 D_801F36D8[][32];

extern s32 func_00131984(void);
extern void func_000f6b10(void *, float *, float *, float *);
extern f32 func_0002CB80(f32 x, f32 y);
extern void func_0013A558(u8, u8, u8 *, u8 *);
extern void func_0013AA40(u8, u8, u8 *, u8 *);
extern void func_0013B350(u8, u8, u8 *, u8 *);

s32 stage_map_check_cell_passable(float x, float z, s32 index);

const double D_801EE090 = 1.0;
const double D_801EE098 = 6.283185307179586;
const char D_801EE0A0[48] = "Value cannot be reached.(MakeRouteList):%d\n";

/* === Screen picking === */

/*
 * Return the first site within 25 pixels of (*screen_x, *screen_y) when
 * wide is set, or 12 otherwise. Both edges count. Overlaps favor the
 * lower site index. Return -1 if no site qualifies.
 */
s32 func_00108500(float *screen_x, float *screen_y, s32 wide)
{
    float point[3];
    float projected_x, projected_y;
    u8 *selector, *camera_selector;
    void **cameras;
    float *first;
    s32 selected = -1, i;
    selector = &D_800E7AC5;
    /* The selected descriptor points to coordinate pairs beginning at offset 0x1C. */
    first = *(float **)((u32)selector - *selector * -4 - 0x35) + 7;

    for (i = 0; i < D_801F1070; ++i) {
        float distance, x, z;
        float *map_point = D_801F0DC8;
        camera_selector = (u8 *)((u32)selector - 5);
        cameras = (void **)((u32)selector - 0x5D);
        /* Only site zero can substitute X and Z. Both paths sample terrain Y. */
        if (i == 0 && func_00131984()) {
            point[0] = x = D_801F0D28[2];
            z = D_801F0D28[4];
            point[1] = func_000F315C(D_800E7AB9, x, point[2] = z);
        } else {
            point[0] = x = first[2 * i];
            z = first[2 * i + 1];
            point[1] = func_000F315C(D_800E7AB9, x, point[2] = z);
        }
        /*
         * Gate the whole search on the cursor world point, even when the
         * projected site center lies in a different cell.
         */
        if (D_801F3658 != -1 && stage_map_check_cell_passable(map_point[0], map_point[2], D_801F3658) < 0)
            continue;
        func_000f6b10(cameras[*camera_selector], point, &projected_x, &projected_y);
        distance = func_0002CB80(projected_x - *screen_x, projected_y - *screen_y);
        if (distance <= 25.0f) {
            if (wide) {
                selected = i;
                break;
            }
            if (!(distance <= 12.0f))
                continue;
            selected = i;
            break;
        }
    }
    return selected;
}

/*
 * Test just the supplied map slot against the screen coordinates. Return
 * index inside the inclusive radius (wide 25, normal 12), or -1 outside.
 */
s32 stage_map_hit_test_unit(f32 *screen_x, f32 *screen_y, s32 index, s32 wide)
{
    MapUnit *unit = g_map_unit_ptrs[index];
    f32 projected_x;
    f32 projected_y;
    f32 distance;
    s32 selected = -1;
    /* Neither eye distance feeds the screen radius test below. */
    func_0002CB80(D_8018F58C->eye[0] - D_801F0DC8[0], D_8018F58C->eye[2] - D_801F0DD0);
    func_0002CB80(D_8018F58C->eye[0] - unit->pos[0], D_8018F58C->eye[2] - unit->pos[2]);
    func_000f6b10(((void **)&g_scenario_resource_containers)[g_scenario_resource_containers.b30 - 10], unit->pos, &projected_x, &projected_y);
    distance = func_0002CB80(projected_x - *screen_x, projected_y - *screen_y);
    if (distance <= 25.0f) {
        if (wide != 0) {
            selected = index;
        } else if (distance <= 12.0f) {
            selected = index;
        }
    }
    return selected;
}

/* === Destination cells === */

/*
 * Return cell for an allowed tile, or -1. Even a finite cost cannot
 * open tile 0x02, 0x0A or 0x17 here.
 */
static __inline__ s32 checked_cell(s32 kind, s32 tile, s32 cell)
{
    if (D_801F36D8[kind][tile] == 0xFFFF || ((tile == 2) | (tile == 10)) || tile == 0x17)
        return -1;
    return cell;
}

/*
 * Check world (x, z) for map slot index. A valid cell can be zero.
 * Return -2 for a destination region beyond its stage cutoff and -1 for
 * other failures. With a nonempty target list, the route editor can show
 * a valid cursor for -1 in target mode 1. That exception excludes -2.
 */
s32 stage_map_check_cell_passable(float x, float z, s32 index)
{
    u8 result[2];
    s32 column, row, cell, kind, stage;
    s32 tile;
    MapUnit *unit;
    u8 *selector, *map;
    /* All four edges are excluded, including the two minima. */
    if (x <= D_801F0D98)
        return -1;
    if (D_801F0DA0 <= x || z <= D_801F0D9C || D_801F0DA4 <= z)
        return -1;
    unit = g_map_unit_ptrs[index];
    kind = unit->unit_kind;
    /*
     * Type 1 borrows cost row 2 here and skips the region test below.
     * Route correction in func_00106F34 uses the original type at +0x70.
     * For a cost of 0xFFFF it tries neighboring cell indices in order
     * of offset (-65, -64, -63, -1, 1, 63, 64, 65). It changes only the
     * cell index and does not repeat the region or tile exclusions.
     */
    if (kind == 1)
        kind = 2;
    /* Scale each positive offset by cells per world unit, then truncate. */
    row = (s32)((z - D_801F0D9C) * D_801F0DAC / (D_801F0DA4 - D_801F0D9C));
    column = (s32)((x - D_801F0D98) * D_801F0DA8 / (D_801F0DA0 - D_801F0D98));
    cell = row * D_801F0DA8 + column;
    /* Selector +0x33 indexes a table of pointers to byte maps. */
    selector = &D_800E7AC3;
    map = *(u8 **)((u32)selector - *selector * -4 - 0x33);
    tile = map[cell];
    /*
     * Region rows have a fixed stride of 64 even though tile rows above
     * use D_801F0DA8. The source is the unit's current cell. Only the
     * destination region is compared with the stage cutoff.
     */
    if (D_801F361C && unit->unit_kind != 1) {
        u8 region;
        stage = D_8018F481;
        if ((u8)stage == 0x27) {
            region = D_801F361C[row * 64 + column];
            if (region >= 10)
                return -2;
            func_0013A558(D_801F361C[unit->map_cell], region, &result[0], &result[1]);
        } else if ((u32)(stage - 0x2F) < 2 || (u32)(stage - 0x3C) < 2) {
            /* Stages 0x2F, 0x30, 0x3C and 0x3D share the larger region range. */
            region = D_801F361C[row * 64 + column];
            if (region >= 19)
                return -2;
            func_0013AA40(D_801F361C[unit->map_cell], region, &result[0], &result[1]);
        } else if ((u8)stage == 0x33) {
            region = D_801F361C[row * 64 + column];
            if (region >= 10)
                return -2;
            func_0013B350(D_801F361C[unit->map_cell], region, &result[0], &result[1]);
        } else
            goto check_tile;
        /*
         * Use the second output from q1_terrain_policy.c for movement.
         * The first output participates in target list filtering elsewhere.
         */
        if (!result[1])
            return -1;
    }
check_tile:
    return checked_cell(kind, tile, cell);
}
