/*
 * Repair squad waypoint and home cells, release route resources and
 * turn a unit toward a pursuit target.
 */
#include "game/map_unit.h"
#include "game/movement_queue_entry.h"
#include "game/route_record.h"
#include "game/unit_cleanup.h"

typedef float f32;
typedef double f64;
typedef struct RuntimeUnit RuntimeUnit;

/* The first three entries are waypoint cells. The fourth is the home tile. */
typedef struct PursuitRoute {
    u8 pad_00[0x58];
    s32 cells[4];             /* +0x58 */
    u8 pad_68[8];
    s32 unit_kind;            /* +0x70 */
} PursuitRoute;

typedef struct CleanupResource {
    u8 pad_00[0x1C];
    u8 *visited;              /* +0x1C */
    u32 *costs;               /* +0x20 */
    s32 *predecessors;        /* +0x24 */
    u8 pad_28[8];
    MovementQueueEntry *queue; /* +0x30 */
    u8 pad_34[8];
    u8 *avoidance_mask;       /* +0x3C */
} CleanupResource;

typedef struct CleanupObject {
    u32 flags;                /* +0x00 */
    u8 pad_04[0x1C];
    u8 waypoint_count;        /* +0x20 */
    u8 pad_21[0x47];
    s32 *path;                /* +0x68 */
    u32 route_state;          /* +0x6C */
    u8 pad_70[0x18];
    s32 timer;                /* +0x88 */
    u8 pad_8C[0x14];
    CleanupResource *search;  /* +0xA0 */
    RouteRecord *route;       /* +0xA4 */
} CleanupObject;

typedef char PursuitRoute_size[(sizeof(PursuitRoute) == 0x74) ? 1 : -1];
typedef char CleanupResource_size[(sizeof(void *) != 4 || sizeof(CleanupResource) == 0x40) ? 1 : -1];
typedef char CleanupObject_size[(sizeof(void *) != 4 || sizeof(CleanupObject) == 0xA8) ? 1 : -1];

extern void *resource_free(void *allocation);
extern void func_0011B344(RuntimeUnit *owner);

extern const f64 D_801EE090;

void func_00106CE0(f32 *current, f32 *desired, f32 step)
{
    /* Keep the input sample distinct from the working comparison value.
       Its actual final refresh lets pinned KMC keep this sample local and
       preserve the retail floating-point allocation. */
    f32 sampled = *desired;
    f32 lower = (f32)((f64)sampled - D_801EE090);
    f32 upper = (f32)((f64)sampled + D_801EE090);
    f32 center = sampled;
    f32 next;

    if (lower < *current) {
        if (*current < center) {
            f32 value = *current;

            if (center - value < value - lower) {
                next = value + step * 0.033333335f;
                if (center <= next)
                    goto store_and_copy;
                goto store_only;
            } else {
                f32 decreased = value - step * 0.033333335f;

                *current = decreased;
                if (decreased < 0.0f) {
                    next = decreased + 1.0f;
                    goto finish_decreasing;
                }
                return;
            }
        }
    }
    {
        f32 value = *current;

        if (upper - value < value - center) {
            f32 increased = value + step * 0.033333335f;

            *current = increased;
            if (1.0f <= increased) {
                next = increased - 1.0f;
                goto finish_increasing;
            }
            return;
        } else {
            next = value - step * 0.033333335f;
            goto finish_decreasing;
        }
    }

    /* The final desired read follows the store even when the pointers alias. */
finish_increasing:
    if (center <= next)
        goto store_and_copy;
    goto store_only;

finish_decreasing:
    if (next <= center)
        goto store_and_copy;

store_only:
    *current = next;
    return;

store_and_copy:
    /* The desired read must follow the first store when the pointers alias.
       Publishing its chained value through next keeps the final load/store
       in the retail result register with pinned KMC. */
    *current = next;
    *current = next = center = *desired;
}

enum { COARSE_BANK_OFFSET = 0x33 };

extern u8 D_800E7AC3;
extern f32 D_801F0D98;
extern f32 D_801F0D9C;
extern f32 D_801F0DA0;
extern f32 D_801F0DA4;
extern u16 D_801F36D8[];
extern f32 D_801E862C[];

f32 func_00106E48(RuntimeUnit *unit, f32 field08, f32 field10)
{
    f32 grid08 = (field08 - D_801F0D98) * 64.0f /
                 (D_801F0DA0 - D_801F0D98);
    f32 grid10 = (field10 - D_801F0D9C) * 64.0f /
                 (D_801F0DA4 - D_801F0D9C);
    u8 *selector = &D_800E7AC3;
    u8 **banks, **selected_bank;
    u8 *lookup;
    s32 column;
    s32 row;
    u32 cell;
    u32 row_index;
    u16 *row_base;
    u16 *row_data;
    u16 value;
    f32 result;

    /* D_800E7AC3 is the coarse selector at +0x33 in the resource table. */
    banks = (u8 **)(selector - COARSE_BANK_OFFSET);
    selected_bank = banks + *selector;
    lookup = *selected_bank;
    column = (s32)grid08;
    row = (s32)grid10;
    cell = ((u32)row << 6) + (u32)column;
    lookup += cell;
    /* Read the row index, then establish its base before forming the stride.
     * This producer order preserves the retail local-register lifetimes. */
    row_index = ((MapUnit *)unit)->unit_kind;
    row_base = D_801F36D8;
    row_data = row_base + row_index * 32;
    value = row_data[*lookup];

    if ((value != 0) & (value < 16))
        result = D_801E862C[value];
    else
        result = 2.0f;
    return result + result;
}

typedef struct StageResourceSelectors {
    u8 pad_00[COARSE_BANK_OFFSET];
    u8 coarse_bank;              /* +0x33 */
} StageResourceSelectors;

extern u8 g_scenario_resource_containers[];

static inline void repair_route_cells(PursuitRoute *route, u8 *map, u16 *row, s32 first, s32 end)
{
    s32 waypoint = first;

    do {
        s32 index = route->cells[waypoint];
        u8 *cell = map + index;
        if (row[*cell] == 0xFFFF) {
            if (index >= 0x41 && row[cell[-0x41]] != 0xFFFF)
                index -= 0x41;
            else if (index >= 0x40 && row[map[index - 0x40]] != 0xFFFF)
                index -= 0x40;
            else if (index >= 0x3F && row[map[index - 0x3F]] != 0xFFFF)
                index -= 0x3F;
            else if (index > 0 && row[map[index - 1]] != 0xFFFF)
                --index;
            else if (index < 0xFFF && row[map[index + 1]] != 0xFFFF)
                ++index;
            else if (index < 0xFC1 && row[map[index + 0x3F]] != 0xFFFF)
                index += 0x3F;
            else if (index < 0xFC0 && row[map[index + 0x40]] != 0xFFFF)
                index += 0x40;
            else if (index < 0xFBF && row[map[index + 0x41]] != 0xFFFF)
                index += 0x41;
            route->cells[waypoint] = index;
        }
        ++waypoint;
    } while (waypoint < end);
}

void func_00106F34(RuntimeUnit *unit)
{
    PursuitRoute *route = (PursuitRoute *)unit;
    u8 *selector = &((StageResourceSelectors *)g_scenario_resource_containers)->coarse_bank;
    u8 **banks = (u8 **)g_scenario_resource_containers;
    u8 *map = banks[*selector];
    u16 *row = &D_801F36D8[route->unit_kind * 32];

    repair_route_cells(route, map, row, 0, 3);
}

void func_001070F4(RuntimeUnit *unit)
{
    PursuitRoute *route = (PursuitRoute *)unit;
    u8 *selector = &((StageResourceSelectors *)g_scenario_resource_containers)->coarse_bank;
    u8 **banks = (u8 **)g_scenario_resource_containers;
    u8 *map = banks[*selector];
    u16 *row = &D_801F36D8[route->unit_kind * 32];

    repair_route_cells(route, map, row, 3, 4);
}

static inline void release_path(CleanupObject *unit)
{
    if (unit->search != 0) {
        if (unit->search->visited != 0) {
            resource_free(unit->search->visited);
            unit->search->visited = 0;
            resource_free(unit->search->costs);
            unit->search->costs = 0;
            resource_free(unit->search->predecessors);
            unit->search->predecessors = 0;
            resource_free(unit->search->queue);
            unit->search->queue = 0;
            if (unit->search->avoidance_mask != 0) {
                resource_free(unit->search->avoidance_mask);
                unit->search->avoidance_mask = 0;
            }
        }
        resource_free(unit->search);
        unit->search = 0;
    }
    if (unit->path != 0) {
        resource_free(unit->path);
        unit->path = 0;
    }
    func_0011B344((RuntimeUnit *)unit);
    unit->timer = 0;
}

void func_001072B8(void *object)
{
    release_path(object);
}

void func_0010738C(CleanupObject *object)
{
    if (object->route == 0) {
        release_path(object);
    }
}

void func_0010746C(void *object)
{
    CleanupObject *unit = object;

    unit->flags &= ~2u;
    unit->route_state = 0;
    unit->waypoint_count = 0;
    unit->flags &= ~4u;
    unit->flags &= ~0x200u;
    release_path(unit);
}

extern u8 D_8018F481;
extern u8 D_801F0DE0[];

void func_0010756C(void)
{
    s32 index;

    for (index = 0; index < g_map_unit_active_count; index++) {
        MapUnit *unit = g_map_unit_ptrs[index];
        u32 flags = unit->flags;

        if (!(flags & 0x40)) {
            if (flags & 0x3002) {
                flags |= 0x00040000;
                unit->flags = flags;
                if (unit->squad_index >= 0x1E) {
                    if (unit->unit_kind == 7)
                        unit->flags = flags & ~0x00040000;
                }
            } else {
                unit->flags = flags & ~0x00040000;
            }
        }
        if (D_8018F481 == 0x36) {
            if (unit->squad_index == 0x1E) {
                flags = unit->flags;
                if (flags & 0x10)
                    unit->flags = flags | 0x00040000;
            }
        }
        if (((s32 *)D_801F0DE0)[0] == 0x1B)
            unit->flags &= ~0x00040000;
        if (((s32 *)D_801F0DE0)[0] == 0x1C)
            unit->flags &= ~0x00040000;
    }
}

extern const f64 D_801EE098;
extern f32 func_0002d3e0(f32 first, f32 second);

void func_0010766C(RuntimeUnit *unit)
{
    MapUnit *source = (MapUnit *)unit;
    /* Reload the candidate list during iteration to preserve KMC loop induction. */
    s32 *list = (s32 *)source->runtime_a0[2];
    f32 minimum = 506.25f;
    s32 best = -1;
    MapUnit *target;

    if (list != 0) {
        s32 index;

        for (index = 0; ((s32 *)source->runtime_a0[2])[index] != -1; index++) {
            s32 id = ((s32 *)source->runtime_a0[2])[index];
            target = g_map_unit_ptrs[id];

            if ((target->flags & 0x11) == 0x11) {
                f32 dx = source->pos[0] - target->pos[0];
                f32 dz = source->pos[2] - target->pos[2];
                f32 distance = dx * dx + dz * dz;

                if (distance < minimum) {
                    minimum = distance;
                    best = id;
                }
            }
        }
        if (best != -1) {
            f32 dx, dz, angle;

            target = g_map_unit_ptrs[best];
            dz = source->pos[2] - target->pos[2];
            dx = target->pos[0] - source->pos[0];
            angle = (f32)((f64)func_0002d3e0(dz, dx) / D_801EE098);

            while (angle < 0.0f)
                angle += 1.0f;
            while (angle >= 1.0f)
                angle -= 1.0f;
            if ((s32)((angle + 0.0625f) * 8.0f) !=
                (s32)((source->angle + 0.0625f) * 8.0f)) {
                source->target_angle = angle;
                source->flags |= 2;
            }
        }
    }
}
