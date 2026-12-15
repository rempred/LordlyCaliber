#include "movement_config.h"
extern int lc_movement_kind(unsigned int);
extern int lc_movement_rule(unsigned int, unsigned int);
extern int lc_movement_profile_selector(unsigned int, int);
extern unsigned char lc_movement_raw(int, int);
extern float lc_movement_factor(unsigned int, float, int);
#include "game/map_unit.h"
#include "game/ovl03_terrain_height.h"
#include "game/unit_cleanup.h"

typedef float f32;
#define FIELD(object, type, offset) (*(type *)((u8 *)(object) + (offset)))
extern u8 g_scenario_resource_containers[], D_800E7AB9;
extern u16 D_801F36D8[], D_801F3758[];
/* The second dimension records the observed byte-row stride only. */
extern u8 D_801EB520[][32];
extern f32 D_801F0D98, D_801F0D9C, D_801F0DA0, D_801F0DA4;
extern f32 func_00020bf0(f32 value);
extern f32 sinf(f32 value);
extern s32 map_unit_reset_to_node_1_if_first_member_unavailable(MapUnit *unit);
extern void map_unit_acquire_pursuit_target(MapUnit *unit);
extern void func_00106F34(MapUnit *unit);

/* Returning the shared row preserves its actual lifetime through the
 * compatibility lookup. No row or map capacity is inferred. */
static inline u16 *select_unit_row(MapUnit *unit)
{
    s32 type = unit->unit_kind;
    if (lc_movement_rule(type, 4))
        return D_801F3758;
    return (u16 *)((u32)D_801F36D8 + (type << 6));
}

/* Keep the countdown computation within each actual movement path; the
 * compiler shares its flag tail while retaining both float comparisons. */
static inline void update_expiry(MapUnit *unit, f32 step)
{
    f32 remaining = unit->floats_ac[1] - step;
    unit->floats_ac[1] = remaining;
    if (remaining < 0.0f) {
        u32 flags = unit->flags;
        u32 cleared = flags & ~0x1000U;
        unit->flags = cleared;
        if (flags & 0x40)
            unit->flags = cleared | 0x10000;
        if (unit->flags & 0x80)
            unit->flags |= 0x8000;
    }
}

void func_00126D24(MapUnit *unit)
{
    f32 angle = unit->floats_ac[0] * 6.2831855f;
    f32 step = 0.1171875f;
    f32 dx = func_00020bf0(angle) * step;
    f32 dz = -(sinf(angle) * step);
    f32 x = unit->pos[0] + dx;
    f32 z = unit->pos[2] + dz;
    u16 *row;
    u8 *map;
    f32 lowX, highX, lowZ, highZ;
    f32 inside;
    s32 index;

    row = select_unit_row(unit);
    map = *(u8 **)(g_scenario_resource_containers + g_scenario_resource_containers[0x33] * 4);

    /* Keep the observed floating status and ordered comparisons. In
     * particular, an unordered coordinate does not enter the map reads. */
    index = 0;
    lowX = D_801F0D98;
    if (lowX < x) {
        highX = D_801F0DA0;
        if (x < highX) {
            lowZ = D_801F0D9C;
            if (lowZ < z) {
                highZ = D_801F0DA4;
                if (z < highZ) {
                    f32 gridZ = ((unit->pos[2] + dz) - lowZ) * 64.0f / (highZ - lowZ);
                    f32 gridX = ((unit->pos[0] + dx) - lowX) * 64.0f / (highX - lowX);
                    index = ((s32)gridZ << 6) + (s32)gridX;
                    inside = 1.0f;
                    goto bounds_ready;
                }
            }
        }
    }
    inside = 0.0f;
bounds_ready:
    if (inside != 0.0f) {
        u8 cell = map[index];
        if (row[cell] != 0xFFFF && D_801EB520[map[unit->map_cell]][cell] == 0) {
            f32 height;
            f32 newZ;
            unit->pos[0] += dx;
            newZ = unit->pos[2] + dz;
            unit->pos[2] = newZ;
            if (lc_movement_rule(unit->unit_kind, 1))
                height = func_000F3428(D_800E7AB9, unit->pos[0], newZ);
            else
                height = func_000F315C(D_800E7AB9, unit->pos[0], newZ);
            unit->pos[1] = height;
            unit->map_cell = index;
            update_expiry(unit, step);
            goto remaining_ready;
        }
    }
    update_expiry(unit, step);
remaining_ready:
    if (unit->flags & 0x1000)
        return;
    func_001072B8(unit);
    if (!(unit->flags & 8) && map_unit_reset_to_node_1_if_first_member_unavailable(unit) != 0)
        return;
    if (unit->bytes_90[1] == 1 && FIELD(unit, s32, 0x84) != -1) {
        FIELD(unit, s32, 0x84) = -1;
        map_unit_acquire_pursuit_target(unit);
        if (FIELD(unit, s32, 0x84) != -1)
            return;
    }
    if ((unit->flags & 0x206) == 6) {
        if (FIELD(unit, s32, 0x24) == unit->field_20) {
            s32 position = FIELD(unit, s32, 0x24) - 1;
            MapUnit *other = g_map_unit_ptrs[FIELD(unit, s32, 0x80)];
            MapUnit *point = (MapUnit *)((u8 *)unit + position * 12);
            f32 gridZ, gridX;
            f32 lowerZ, lowerX;
            FIELD(point, f32, 0x28) = other->pos[0];
            FIELD(point, f32, 0x30) = other->pos[2];
            FIELD(point, f32, 0x2C) = other->pos[1];
            lowerZ = D_801F0D9C;
            gridZ = (FIELD(point, f32, 0x30) - lowerZ) * 64.0f / (D_801F0DA4 - lowerZ);
            lowerX = D_801F0D98;
            gridX = (FIELD(point, f32, 0x28) - lowerX) * 64.0f / (D_801F0DA0 - lowerX);
            FIELD(unit, s32, 0x58 + position * 4) = ((s32)gridZ << 6) + (s32)gridX;
            /* The accepted full helper reads only the unit argument. Its
             * residual a1/a2/a3 values are not additional callee inputs. */
            func_00106F34(unit);
        }
    }
}
