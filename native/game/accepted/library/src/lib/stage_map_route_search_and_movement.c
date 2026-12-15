/*
 * Run the route search and follow the selected path. Update the unit
 * position, terrain height and heading as it moves between waypoints.
 */
#include "game/map_unit.h"
#include "game/route_record.h"
#include "game/movement_queue_entry.h"
#include "common/bcopy.h"
#include "game/ovl03_terrain_height.h"
#include "game/stage_map_selection.h"
#include "common/syncprintf.h"
#include "game/unit_cleanup.h"
#include "game/unit_record_lookup.h"

typedef float f32;
typedef double f64;
typedef struct RuntimeUnit RuntimeUnit;

/* The search and its grid metadata use 32-bit pointers on the target. */
typedef struct MovementMetadata {
    float bounds[4];             /* +0x00, min X, min Z, max X, max Z */
    s32 width, height;           /* +0x10 */
    u8 *cells;                   /* +0x18 */
    u16 *cell_costs;             /* +0x1C */
} MovementMetadata;

typedef struct MovementSearch {
    s32 start_cell, goal_cell;   /* +0x00 */
    u32 min_x, min_y;            /* +0x08 */
    u32 max_x, max_y;            /* +0x10 */
    MovementMetadata *grid;      /* +0x18 */
    u8 *visited;                 /* +0x1C */
    u32 *costs;                  /* +0x20 */
    s32 *predecessors;           /* +0x24 */
    s32 in_progress;             /* +0x28 */
    s32 current_cell;            /* +0x2C */
    MovementQueueEntry *queue;   /* +0x30 */
    s32 head, tail;              /* +0x34 */
    u8 *avoidance_mask;          /* +0x3C */
} MovementSearch;

typedef char MovementMetadata_size[(sizeof(void *) != 4 || sizeof(MovementMetadata) == 0x20) ? 1 : -1];
typedef char MovementSearch_size[(sizeof(void *) != 4 || sizeof(MovementSearch) == 0x40) ? 1 : -1];

typedef struct RoutePoint {
    f32 x, y, z;
} RoutePoint;

/* Movement indexes the three waypoints and the saved destination as four
 * consecutive positions, with the corresponding cells in a second array. */
typedef struct MovementUnit {
    u32 flags;                   /* +0x00 */
    u8 squad_index;              /* +0x04 */
    u8 pad_05[3];
    f32 pos[3];                  /* +0x08 */
    s32 map_cell;                /* +0x14 */
    f32 angle, target_angle;     /* +0x18 */
    u8 waypoint_count;           /* +0x20 */
    u8 pad_21[3];
    s32 waypoint;                /* +0x24, one-based */
    RoutePoint points[4];        /* +0x28 */
    s32 cells[4];                /* +0x58 */
    s32 *path;                   /* +0x68 */
    s32 route_state;             /* +0x6C */
    s32 unit_kind;               /* +0x70 */
    s32 location;                /* +0x74 */
    u32 requests;                /* +0x78 */
    s32 request_arg;             /* +0x7C */
    s32 target;                  /* +0x80 */
    s32 pursuit_target;          /* +0x84 */
    s32 timer;                   /* +0x88 */
    s32 refresh_counter;         /* +0x8C */
    u8 pad_90;
    u8 route_mode, idle_mode;    /* +0x91 */
    u8 pad_93[0x0D];
    MovementSearch *search;      /* +0xA0 */
    RouteRecord *route;          /* +0xA4 */
    s32 *candidates;             /* +0xA8 */
    u8 pad_AC[0x0C];
    u8 field_B8, field_B9;       /* +0xB8 */
    u8 pad_BA[6];
} MovementUnit;

typedef char RoutePoint_size[(sizeof(RoutePoint) == 12) ? 1 : -1];
typedef char MovementUnit_size[(sizeof(void *) != 4 || sizeof(MovementUnit) == sizeof(MapUnit)) ? 1 : -1];

extern u8 D_801F0D98[];
extern const f64 D_801EE730, D_801EE738;
extern void *resource_free(void *object);
extern f32 func_0002CB80(f32 first, f32 second);
extern f32 func_0002d3e0(f32 first, f32 second);
extern void func_0011AB74(f32 value, RuntimeUnit *unit, f32 *firstOut, f32 *secondOut);
extern f32 func_00106E48(RuntimeUnit *unit, f32 first, f32 second);
extern void func_00106CE0(f32 *first, f32 *second, f32 step);
extern void func_0011B344(RuntimeUnit *unit);
extern void map_unit_acquire_pursuit_target(RuntimeUnit *unit);
extern void func_00106F34(RuntimeUnit *unit);
extern void func_00131828(RuntimeUnit *unit);
extern s32 map_unit_is_valid_listed_target(RuntimeUnit *unit, s32 index);

static inline u32 clear_flags(u32 value, u32 mask)
{
    return value & ~mask;
}

static inline void publish_point(MovementUnit *movement, f32 x, f32 y, f32 z)
{
    movement->pos[1] = y;
    movement->pos[0] = x;
    movement->pos[2] = z;
}

/* The current direct caller ignores the result. No float return is inferred
 * from the unrelated value left in f0 on several exits. */
void func_00125460(s32 selector, RuntimeUnit *unit)
{
    /* Keep one live pointer in KMC, converting back only for opaque unit calls. */
    MovementUnit *movement = (MovementUnit *)unit;
    RouteRecord *record = movement->route;
    f32 oldX = movement->pos[0];
    f32 oldZ = movement->pos[2];
    f32 oldY = movement->pos[1];
    f32 previousProgress = 0.0f;
    f32 outX, outZ;
    f32 dx, dz;
    s32 completed = 0;

    if (record != 0) {
        f32 height, stepPenalty, progress;
        previousProgress = record->field1C;
        func_0011AB74(previousProgress, (RuntimeUnit *)movement, &outX, &outZ);
        if (movement->unit_kind == 1)
            height = func_000F3428(selector, outX, outZ);
        else
            height = func_000F315C(selector, outX, outZ);
        publish_point(movement, outX, height, outZ);
        stepPenalty = func_00106E48((RuntimeUnit *)movement, outX, outZ);
        progress = record->field1C + record->field18 * (35.0f - stepPenalty) / 100.0f;
        record->field1C = progress;
        if (1.0f <= progress)
            completed = 1;
    } else {
        f32 distance, stepPenalty, step;
        if ((((movement->flags & 0x2000) == 0 && movement->route_mode == 1) ||
             ((movement->flags & 0x2000) != 0 && movement->idle_mode == 1)) &&
            movement->pursuit_target != -1) {
            dx = movement->points[3].x - movement->pos[0];
            dz = movement->points[3].z - movement->pos[2];
        } else {
            s32 index = movement->waypoint - 1;
            dx = movement->points[index].x - movement->pos[0];
            dz = movement->points[index].z - movement->pos[2];
        }
        distance = func_0002CB80(dx, dz);
        step = 0.01171875f;
        stepPenalty = func_00106E48((RuntimeUnit *)movement, movement->pos[0], movement->pos[2]);
        if (step < distance) {
            f32 factor;
            f32 newZ;
            factor = ((step / distance) * (35.0f - stepPenalty)) / 100.0f;
            dx *= factor;
            dz *= factor;
            movement->pos[0] += dx;
            newZ = movement->pos[2] + dz;
            movement->pos[2] = newZ;
            if (movement->unit_kind == 1)
                movement->pos[1] = func_000F3428(selector, movement->pos[0], newZ);
            else
                movement->pos[1] = func_000F315C(selector, movement->pos[0], newZ);
        } else {
            if ((((movement->flags & 0x2000) == 0 && movement->route_mode == 1) ||
                 ((movement->flags & 0x2000) != 0 && movement->idle_mode == 1)) &&
                movement->pursuit_target != -1) {
                movement->pos[0] = movement->points[3].x;
                movement->pos[2] = movement->points[3].z;
            } else {
                movement->pos[0] = movement->points[movement->waypoint - 1].x;
                movement->pos[2] = movement->points[movement->waypoint - 1].z;
            }
            if (movement->unit_kind == 1)
                movement->pos[1] = func_000F3428(selector, movement->pos[0], movement->pos[2]);
            else
                movement->pos[1] = func_000F315C(selector, movement->pos[0], movement->pos[2]);
            completed = 1;
        }
    }

    dx = movement->pos[0] - oldX;
    dz = movement->pos[2] - oldZ;
    if (dx == 0.0f) {
        if (dz > 0.0f)
            movement->target_angle = 0.75f;
        else if (dz < 0.0f)
            movement->target_angle = 0.25f;
    } else if (dz == 0.0f) {
        if (dx > 0.0f)
            movement->target_angle = 0.0f;
        else if (dx < 0.0f)
            movement->target_angle = 0.5f;
    } else {
        f32 heading = (f32)(D_801EE738 - (f64)func_0002d3e0(dz, dx) / D_801EE730);
        movement->target_angle = heading;
        if (heading < 0.0f) {
            do {
                movement->target_angle += 1.0f;
            } while (movement->target_angle < 0.0f);
        }
        {
            f32 heading = movement->target_angle;
            if (1.0f <= heading) {
                do {
                    heading -= 1.0f;
                    movement->target_angle = heading;
                } while (1.0f <= heading);
            }
        }
    }
    func_00106CE0(&movement->angle, &movement->target_angle, 1.0f);
    if (movement->angle != movement->target_angle) {
        movement->pos[0] = oldX;
        movement->pos[2] = oldZ;
        movement->pos[1] = oldY;
        if (record != 0)
            record->field1C = previousProgress;
        completed = 0;
    }

    if (completed != 0) {
        s32 stopped = 0;
        resource_free(movement->path);
        movement->path = 0;
        resource_free(movement->search);
        movement->search = 0;
        func_0011B344((RuntimeUnit *)movement);
        if ((((movement->flags & 0x2000) == 0 && movement->route_mode == 1) ||
             ((movement->flags & 0x2000) != 0 && movement->idle_mode == 1)) &&
            movement->pursuit_target != -1) {
            movement->pursuit_target = -1;
            map_unit_acquire_pursuit_target((RuntimeUnit *)movement);
            stopped = 1;
            if (movement->pursuit_target != -1)
                return;
        }
        if ((movement->flags & 0x204) == 4) {
            s32 *list = movement->candidates;
            MapUnit *other = g_map_unit_ptrs[movement->target];
            s32 noIdMatch = 1;
            u32 failedFlags;
            if (list != 0 && *list != -1) {
                /* KMC keeps the minimum Z address as the base of the bounds array. */
                f32 *limits = &((MovementMetadata *)D_801F0D98)->bounds[1];
                f32 gridScale = 64.0f;
                s32 candidate = 0;
                do {
                    if (list[candidate] == movement->target) {
                        if ((other->flags & 0x31) == 0x31) {
                            f32 lowZ, lowX;
                            f32 z, x;
                            s32 count, last;

                            movement->points[movement->waypoint_count - 1].x = other->pos[0];
                            movement->points[movement->waypoint_count - 1].z = other->pos[2];
                            movement->points[movement->waypoint_count - 1].y = other->pos[1];
                            count = movement->waypoint_count;
                            last = count - 1;
                            lowZ = limits[0];
                            z = (movement->points[last].z - lowZ) * gridScale / (limits[2] - lowZ);
                            lowX = limits[-1];
                            x = (movement->points[last].x - lowX) * gridScale / (limits[1] - lowX);
                            movement->cells[count - 1] = ((s32)z << 6) + (s32)x;
                            func_00106F34((RuntimeUnit *)movement);
                            {
                                s32 current;
                                u32 pointCount = movement->waypoint_count;
                                current = ((volatile MovementUnit *)movement)->waypoint;
                                if (((u32)current != pointCount) & (stopped == 0))
                                    movement->waypoint = current + 1;
                            }
                            return;
                        }
                        /* Only failed masks reach the flag reader. Keeping
                         * this clear here preserves mask allocation; DBR
                         * speculates it into the retail branch slot. */
                        noIdMatch = 0;
                    }
                    list = movement->candidates;
                    candidate++;
                } while (list[candidate] != -1);
            }
            /* Preserve both real search-failure paths until late cross-jumping;
             * each performs the original flags load once. */
            if (noIdMatch)
                failedFlags = movement->flags;
            else
                failedFlags = movement->flags;
            if ((failedFlags & 8) && movement->squad_index < 30)
                movement->requests |= 2;
            {
                u32 flags = clear_flags(clear_flags(movement->flags, 4), 0x200);
                u8 count = movement->waypoint_count;
                movement->flags = flags;
                if (movement->waypoint == count) {
                    movement->flags = flags & ~2U;
                    movement->waypoint_count = 0;
                    movement->route_state = 0;
                    return;
                }
                movement->waypoint_count = count - 1;
            }
        }
        if (stopped != 0)
            return;
        if (movement->waypoint != movement->waypoint_count) {
            movement->waypoint += 1;
            movement->route_state = 1;
            return;
        }
        {
            u32 flags = movement->flags;
            u32 cleared = clear_flags(clear_flags(clear_flags(flags, 4), 0x200), 2);
            movement->waypoint_count = 0;
            movement->route_state = 0;
            movement->flags = cleared;
            if (flags & 0x2000) {
                movement->flags = cleared & ~0x2000U;
            } else if ((flags & 8) && !(movement->requests & 2)) {
                if (movement->squad_index < 30) {
                    s32 value = func_00139E70(movement) & 0xFF;
                    if (value != 0) {
                        movement->request_arg = value;
                        movement->requests |= 0x200000;
                    } else {
                        movement->requests |= 1;
                    }
                }
                if ((movement->requests & 0x200001) &&
                    (func_0012DA10(movement) == 0 || func_0012DA9C(movement) != 0))
                    movement->requests = clear_flags(clear_flags(movement->requests, 1), 0x200000) | 0x100000;
            }
        }
        {
            /* A saved destination suppresses the arrival request. */
            u32 snapshotMask = 0x800000;
            if (movement->flags & snapshotMask) {
                snapshotMask = ~1U;
                movement->requests &= snapshotMask;
            }
            /* Volatile preserves both squad index reads in KMC. */
            if (((volatile MovementUnit *)movement)->squad_index >= 30 ||
                (u32)(movement->idle_mode - 1) >= 2) {
                u32 flags = movement->flags;
                u32 snapshotBit = 0x800000;
                if (!(flags & snapshotBit)) {
                    if (((volatile MovementUnit *)movement)->squad_index < 30) {
                        if (movement->location != -1 && movement->idle_mode == 0) {
                            f32 x = movement->pos[0];
                            f32 y = movement->pos[1];
                            f32 z = movement->pos[2];
                            s32 index = movement->map_cell;
                            movement->flags = flags | snapshotBit;
                            movement->points[3].x = x;
                            movement->points[3].y = y;
                            movement->points[3].z = z;
                            movement->cells[3] = index;
                        } else {
                            movement->flags &= ~0x800000U;
                        }
                    } else {
                        f32 x = movement->pos[0];
                        f32 y = movement->pos[1];
                        f32 z = movement->pos[2];
                        s32 index = movement->map_cell;
                        movement->flags = flags & ~0x800000U;
                        movement->points[3].x = x;
                        movement->points[3].y = y;
                        movement->points[3].z = z;
                        movement->cells[3] = index;
                    }
                }
            }
        }
        func_00131828((RuntimeUnit *)movement);
        return;
    }

    /* The unsigned comparison keeps a separate KMC read of the target. */
    if ((movement->flags & 0x204) != 4 || movement->waypoint != movement->waypoint_count) {
        if (!(((movement->flags & 0x2000) == 0 && movement->route_mode == 1 && movement->pursuit_target != -1) ||
             ((movement->flags & 0x2000) != 0 && movement->idle_mode == 1 && (u32)movement->pursuit_target != 0xFFFFFFFFU)))
            return;
    }
    {
        u32 timer = (u32)movement->refresh_counter;
        s32 next;
        s32 index, position;
        if (timer >= 91) {
            movement->refresh_counter = 90;
            return;
        }
        next = timer - 1;
        movement->refresh_counter = next;
        if (next >= 0)
            return;
        movement->refresh_counter = 90;
        func_001072B8(movement);
        position = 3;
        if ((movement->flags & 0x204) == 4 && movement->waypoint == movement->waypoint_count) {
            index = movement->target;
            position = movement->waypoint - 1;
        } else {
            index = movement->pursuit_target;
        }
        if (map_unit_is_valid_listed_target((RuntimeUnit *)movement, index) != 0) {
            movement->points[position].x = g_map_unit_ptrs[index]->pos[0];
            movement->points[position].y = g_map_unit_ptrs[index]->pos[1];
            movement->points[position].z = g_map_unit_ptrs[index]->pos[2];
            movement->cells[position] = g_map_unit_ptrs[index]->map_cell;
            return;
        }
        if ((movement->flags & 0x204) != 4 || movement->waypoint != movement->waypoint_count)
            movement->pursuit_target = -1;
    }
}

typedef struct StageResourceSelectors {
    u8 pad_00[0x33];
    u8 coarse_bank;              /* +0x33 */
} StageResourceSelectors;

typedef struct MovementAux MovementAux;
extern u8 g_scenario_resource_containers[];
extern f32 D_801F0D9C, D_801F0DA0, D_801F0DA4;
extern s32 D_801F0DA8, D_801F0DAC;
extern u8 *D_801F0DB0;
extern u16 *D_801F0DB4;
extern u16 D_801F36D8[];
extern const u8 D_801EE740[];
extern void *resource_alloc(u32 bytes);
extern s32 func_00125298(RuntimeUnit *unit);
extern s32 func_00107E38(MovementAux *aux);
extern void func_001289BC(RuntimeUnit *unit);
extern s32 func_0012469C(RuntimeUnit *unit, f32 *point);
extern s32 *func_00107D60(s32 first, s32 last, s32 *predecessors);
extern void func_0011AECC(RuntimeUnit *unit);

/* Scalar stores keep KMC from fetching the grid dimensions before the
 * preceding stores to the search workspace. */
static inline void init_search_buffers(MovementSearch *aux, s32 targetCell)
{
    u32 *max_x = &aux->max_x;
    u32 *max_y = &aux->max_y;
    u32 *min_x = &aux->min_x;
    u32 *min_y = &aux->min_y;
    MovementMetadata **grid = &aux->grid;
    s32 *goal = &aux->goal_cell;
    u8 **visited;
    u32 **costs;
    s32 **predecessors;
    s32 width, height;

    *max_x = 0x3F;
    *max_y = 0x3F;
    *min_x = 0;
    *min_y = 0;
    *grid = (MovementMetadata *)D_801F0D98;
    *goal = targetCell;

    visited = &aux->visited;
    *visited = resource_alloc(D_801F0DA8 * D_801F0DAC);
    costs = &aux->costs;
    *costs = resource_alloc(D_801F0DA8 * (D_801F0DAC << 2));
    predecessors = &aux->predecessors;
    *predecessors = resource_alloc(D_801F0DA8 * (D_801F0DAC << 2));
    height = D_801F0DAC;
    width = D_801F0DA8;
    height *= sizeof(*aux->queue);
    aux->queue = resource_alloc(width * height);
    aux->avoidance_mask = 0;
}

/* The complete owner contains the return delay and a four-byte original
 * alignment tail. This independent research does not supply that tail or
 * change the accepted owner/producer contract. */
void func_00125F84(RuntimeUnit *unit, s32 selector, s32 *state)
{
    MovementUnit *movement = (MovementUnit *)unit;
    MovementSearch *aux;
    MovementSearch *current;
    s32 *path;
    s32 target;
    f32 point[3];

    if (movement->waypoint_count == 0) {
        func_00106CE0(&movement->angle, &movement->target_angle, 1.0f);
        if (movement->angle == movement->target_angle) {
            u32 flags = movement->flags & ~2U;
            movement->flags = flags;
            if (movement->squad_index < 30) {
                u8 mode = movement->idle_mode;
                if ((u32)(mode - 1) < 2)
                    return;
                if (movement->location == -1)
                    return;
                if (mode != 0)
                    return;
                {
                    f32 x = movement->pos[0];
                    f32 y = movement->pos[1];
                    f32 z = movement->pos[2];
                    s32 index = movement->map_cell;
                    movement->flags = flags | 0x800000;
                    movement->points[3].x = x;
                    movement->points[3].y = y;
                    movement->points[3].z = z;
                    movement->cells[3] = index;
                }
            }
        }
        return;
    }

    current = movement->search;
    if (current == 0) {
        s32 ready;
        if (*state != 0)
            return;
        aux = movement->search = resource_alloc(sizeof(*aux));
        if (aux != 0) {
            s32 position;
            bzero(aux, sizeof(*aux));
            aux->start_cell = movement->map_cell;
            if ((((movement->flags & 0x2000) == 0 && movement->route_mode == 1) ||
                 ((movement->flags & 0x2000) != 0 && movement->idle_mode == 1)) &&
                movement->pursuit_target != -1) {
                position = 3;
            } else {
                position = movement->waypoint - 1;
            }
            init_search_buffers(aux, movement->cells[position]);
            ready = 1;
            if (!(movement->flags & 0x2000) && movement->route_mode == 2)
                ready = func_00125298((RuntimeUnit *)movement);
            aux->in_progress = 0;
            aux->current_cell = 0;
        } else {
            ready = 0;
        }
        {
            u32 row = (u32)movement->unit_kind * 32;
            u8 *coarseBank = &((StageResourceSelectors *)g_scenario_resource_containers)->coarse_bank;
            u8 **banks = (u8 **)g_scenario_resource_containers;
            u8 **selectedMap = banks + *coarseBank;
            D_801F0DB4 = &D_801F36D8[row];
            D_801F0DB0 = *selectedMap;
        }
        if (aux == 0 || aux->visited == 0 || aux->costs == 0 ||
            aux->predecessors == 0 || ((aux->queue == 0) | (ready == 0))) {
            func_00023940((const char *)D_801EE740);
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
                if (aux->avoidance_mask != 0) {
                    resource_free(aux->avoidance_mask);
                    aux->avoidance_mask = 0;
                }
            }
            if (movement->search != 0) {
                resource_free(movement->search);
                movement->search = 0;
            }
            return;
        }
        if (!(movement->flags & 0x2000) && movement->route_mode == 2) {
            MovementSearch *latest = movement->search;
            u8 *buffer = latest->avoidance_mask;
            if (buffer != 0 && (buffer[latest->goal_cell] != 0 || buffer[latest->start_cell] != 0))
                return;
        }
        current = movement->search;
        func_00107E38((MovementAux *)current);
        *state = 1;
        return;
    }
    if (current->in_progress != 0) {
        if (*state != 0)
            return;
        func_00107E38((MovementAux *)current);
        *state = 1;
        return;
    }
    if (!(movement->flags & 0x2000) && movement->route_mode == 2)
        movement->timer -= 1;
    if (movement->path != 0) {
        func_00125460(selector, (RuntimeUnit *)movement);
        return;
    }
    aux = movement->search;
    path = 0;
    /* Volatile views preserve KMC's load order for the visited array and target cell. */
    if ((((movement->flags & 0x2000) == 0 && movement->route_mode == 1) ||
         ((movement->flags & 0x2000) != 0 && movement->idle_mode == 1)) &&
        movement->pursuit_target != -1) {
        u8 *visited = ((volatile MovementSearch *)aux)->visited;
        target = ((volatile MovementUnit *)movement)->cells[3];
        if (visited[target] != 0) {
            path = func_00107D60(movement->map_cell, target, aux->predecessors);
        } else if ((movement->field_B8 & 0xF0) != 0x10) {
            movement->field_B8 = 0x10;
            movement->field_B9 = 2;
            func_001072B8(movement);
            movement->pursuit_target = -1;
        }
    } else if (!(movement->flags & 0x2000) && movement->route_mode == 2) {
        u8 *buffer = aux->avoidance_mask;
        if (buffer != 0 && buffer[aux->start_cell] != 0) {
            func_001289BC((RuntimeUnit *)movement);
        } else {
            do {
                if (buffer == 0 || buffer[aux->goal_cell] == 0) {
                    s32 position = movement->waypoint;
                    u8 *visited = ((volatile MovementSearch *)aux)->visited;
                    target = ((volatile MovementUnit *)movement)->cells[position - 1];
                    if (visited[target] != 0) {
                        path = func_00107D60(movement->map_cell, target, aux->predecessors);
                        break;
                    }
                }
                if ((movement->field_B8 & 0xF0) != 0x10) {
                    func_001072B8(movement);
                    if ((movement->flags & 0x08000000) && func_0012469C((RuntimeUnit *)movement, point) != -1) {
                        f32 lowZ, z, lowX, x;
                        f32 pointZ;
                        if (movement->pos[0] == point[0] && movement->pos[2] == point[2])
                            point[2] += 0.0001f;
                        {
                            /* Scalar stores keep the point update ahead of the bounds loads. */
                            f32 *destX = &movement->points[0].x;
                            f32 *destY = &movement->points[0].y;
                            f32 *destZ = &movement->points[0].z;
                            *destX = point[0];
                            *destY = point[1];
                            *destZ = point[2];
                        }
                        /* Preserve the existing point read before the bounds read,
                         * with input and result in separate source objects. Reusing
                         * z for both phases changes the pinned compiler allocation. */
                        pointZ = point[2];
                        lowZ = D_801F0D9C;
                        z = (pointZ - lowZ) * 64.0f / (D_801F0DA4 - lowZ);
                        lowX = ((MovementMetadata *)D_801F0D98)->bounds[0];
                        x = (point[0] - lowX) * 64.0f / (D_801F0DA0 - lowX);
                        movement->cells[0] = ((s32)z << 6) + (s32)x;
                    } else {
                        movement->field_B8 = 0x10;
                        movement->field_B9 = 2;
                    }
                }
            } while (0);
        }
    } else {
        s32 position = movement->waypoint;
        u8 *visited = ((volatile MovementSearch *)aux)->visited;
        target = ((volatile MovementUnit *)movement)->cells[position - 1];
        if (visited[target] != 0) {
            path = func_00107D60(movement->map_cell, target, aux->predecessors);
        } else if ((movement->field_B8 & 0xF0) != 0x10) {
            movement->field_B8 = 0x10;
            movement->field_B9 = 2;
            func_001072B8(movement);
            if ((movement->flags & 0x204) == 4 && movement->waypoint == movement->waypoint_count) {
                s32 position = movement->waypoint - 1;
                s32 index = movement->target;

                movement->points[position].x = g_map_unit_ptrs[index]->pos[0];
                movement->points[position].y = g_map_unit_ptrs[index]->pos[1];
                movement->points[position].z = g_map_unit_ptrs[index]->pos[2];
                movement->cells[position] = g_map_unit_ptrs[index]->map_cell;
            }
        }
    }
    if (path != 0) {
        movement->path = path;
        resource_free(aux->visited);
        aux->visited = 0;
        resource_free(aux->costs);
        aux->costs = 0;
        resource_free(aux->predecessors);
        aux->predecessors = 0;
        resource_free(aux->queue);
        aux->queue = 0;
        if (aux->avoidance_mask != 0) {
            resource_free(aux->avoidance_mask);
            aux->avoidance_mask = 0;
        }
        func_0011AECC((RuntimeUnit *)movement);
        movement->route_state = 1;
    }
}
