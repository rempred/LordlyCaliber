/*
 * Update the movement queue and neighboring cell costs, then use
 * predecessor links to reconstruct a path between two cells.
 */
#include "game/movement_queue_entry.h"
extern const char D_801EE0A0[];
extern void func_00023940(const char *format, ...);
extern void *resource_alloc(u32 bytes);

s32 *func_00107D60(s32 first, s32 last, s32 *predecessors)
{
    s32 count;
    s32 current;
    s32 *list;

    if (first == last) {
        count = 1;
    } else {
        current = last;
        count = 2;
        for (;;) {
            current = predecessors[current];
            if (current >= 0x1000) {
                func_00023940(D_801EE0A0, current);
                /* The original diagnostic return enters a permanent self-loop. */
                for (;;) {}
            }
            if (current == first)
                break;
            ++count;
        }
    }

    list = resource_alloc((count + 1) * sizeof(*list));
    list[count] = -1;
    --count;
    current = last;
    while (count >= 0) {
        list[count] = current;
        current = predecessors[current];
        --count;
    }
    return list;
}

typedef struct MovementAux MovementAux;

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

extern u8 D_801EB520[][32];
extern s32 D_801E8670;
extern s32 func_001079EC(MovementQueueEntry *queue, s32 *field34,
                        s32 index, u32 oldCost);

/* The accepted physical owner also contains eight zero tail bytes. This C
 * describes its complete executable body; it adds no synthetic padding.
 * The original separate table_00142810 remains its own assembly owner. */
s32 func_00107E38(MovementAux *aux)
{
    MovementSearch *search = (MovementSearch *)aux;
    MovementMetadata *metadata;
    union { u8 *cell; s32 reset; } cellOrReset;
    u32 blockedCost;
    s32 *head;
    s32 *tail;
    s32 current;
    s32 width;
    s32 height;
    union { s32 initialIndex; s32 next; } indexOrNext;
    u8 *cells;
    u16 *cellCosts;
    u8 *flags;
    u32 *costs;
    s32 *predecessors;
    MovementQueueEntry *queue;

    metadata = search->grid;
    width = metadata->width;
    height = metadata->height;
    cells = metadata->cells;
    cellCosts = metadata->cell_costs;
    flags = search->visited;
    costs = search->costs;
    predecessors = search->predecessors;
    queue = search->queue;

    if (search->in_progress == 0) {
        s32 count = height * width;

        search->in_progress = 1;
        indexOrNext.initialIndex = search->start_cell;
        search->current_cell = indexOrNext.initialIndex;
        for (current = 0; current < count; ++current) {
            flags[current] = 0;
            costs[current] = ~0U;
        }
        costs[search->current_cell] = 0;
        {
            /* Capture the real queue marker before the counter setup. */
            s32 emptyQueueLink = -1;
            for (current = 0xFFF; current >= 0; --current)
                queue[current].field04 = emptyQueueLink;
        }
        search->head = 0;
        search->tail = 0;
        queue[search->head].field00 = -1;
        queue[search->head].field02 = -1;
        queue[search->head].field08 = ~0U;
        queue[search->head].field04 = -1;
    }

    blockedCost = 0xFFFF;
    for (;;) {
        u8 *currentCell;
        u8 *aboveCell;
        u8 *belowCell;
        u32 *currentCost;
        s32 currentBlocked;
        u32 currentCellId;
        s32 x;
        s32 y;
        s32 direction;

        current = search->current_cell;
        search->current_cell = -1;
        cellOrReset.cell = &cells[current];
        /* Read before copying the pointer so KMC retains the address copy. */
        currentCellId = *cellOrReset.cell;
        currentCell = cellOrReset.cell;
        aboveCell = cells + (current - width);
        belowCell = cells + (current + width);
        /* KMC needs the scaled cell index first in both cost address additions. */
        currentCost = (u32 *)((u32)current * sizeof(*costs) + (u32)costs);
        currentBlocked = cellCosts[currentCellId] == 0xFFFF;
        y = current / width;
        x = current % width;
        flags[current] = 1;
        for (direction = 1; direction < 9; ++direction) {
            s32 neighbor = -1;
            u8 *mask;
            u32 fiveCost;
            u32 step;
            u32 sum;
            u32 oldCost;
            union { s32 horizontal; u32 currentWord; } work;
            u32 *neighborCost;

            switch (direction) {
            case 1: {
                u32 inverse;
                s32 nonzero;
                s32 diagonalGuard;
                if (search->min_x < (u32)x) {
                    if (search->min_y < (u32)y) {
                        work.horizontal = current - 1;
                        neighbor = work.horizontal - width;
                    }
                }
                inverse = ~neighbor;
                nonzero = inverse != 0;
                diagonalGuard = nonzero & currentBlocked;
                if (diagonalGuard &&
                    cellCosts[currentCell[-1]] == blockedCost &&
                    cellCosts[*aboveCell] == blockedCost)
                    neighbor = -1;
                break;
            }
            case 2:
                if (search->min_y < (u32)y)
                    neighbor = current - width;
                break;
            case 3: {
                u32 inverse;
                s32 nonzero;
                s32 diagonalGuard;
                if ((u32)x < search->max_x) {
                    if (search->min_y < (u32)y) {
                        work.horizontal = current + 1;
                        neighbor = work.horizontal - width;
                    }
                }
                inverse = ~neighbor;
                nonzero = inverse != 0;
                diagonalGuard = nonzero & currentBlocked;
                if (diagonalGuard &&
                    cellCosts[currentCell[1]] == blockedCost &&
                    cellCosts[*aboveCell] == blockedCost)
                    neighbor = -1;
                break;
            }
            case 4:
                if (search->min_x < (u32)x)
                    neighbor = current - 1;
                break;
            case 5:
                if ((u32)x < search->max_x)
                    neighbor = current + 1;
                break;
            case 6: {
                u32 inverse;
                s32 nonzero;
                s32 diagonalGuard;
                if (search->min_x < (u32)x) {
                    if ((u32)y < search->max_y) {
                        work.horizontal = current - 1;
                        neighbor = work.horizontal + width;
                    }
                }
                inverse = ~neighbor;
                nonzero = inverse != 0;
                diagonalGuard = nonzero & currentBlocked;
                if (diagonalGuard &&
                    cellCosts[currentCell[-1]] == blockedCost &&
                    cellCosts[*belowCell] == blockedCost)
                    neighbor = -1;
                break;
            }
            case 7:
                if ((u32)y < search->max_y)
                    neighbor = current + width;
                break;
            case 8: {
                u32 inverse;
                s32 nonzero;
                s32 diagonalGuard;
                if ((u32)x < search->max_x) {
                    if ((u32)y < search->max_y) {
                        work.horizontal = current + 1;
                        neighbor = work.horizontal + width;
                    }
                }
                inverse = ~neighbor;
                nonzero = inverse != 0;
                diagonalGuard = nonzero & currentBlocked;
                if (diagonalGuard &&
                    cellCosts[currentCell[1]] == blockedCost &&
                    cellCosts[*belowCell] == blockedCost)
                    neighbor = -1;
                break;
            }
            }

            if (neighbor == -1 || flags[neighbor] != 0)
                continue;
            mask = search->avoidance_mask;
            if (mask != 0 && mask[neighbor] != 0)
                continue;
            if (neighbor == search->goal_cell) {
                step = 1;
            } else {
                u8 cell = cells[neighbor];
                u8 *transitionRow;
                step = cellCosts[cell];
                if (step == blockedCost)
                    continue;
                transitionRow = D_801EB520[cells[current]];
                if (transitionRow[cell] != 0)
                    continue;
            }

            /* Preserve the unsigned arithmetic sequence, including the
             * common scaling of the goal's literal base cost. */
            fiveCost = step * 5;
            step = fiveCost * 2;
            if (((direction == 1) | (direction == 3)) ||
                ((direction == 6) | (direction == 8))) {
                u32 numerator = (fiveCost * 16 - step) * 2;
                step = numerator / 10U;
            }
            work.currentWord = *currentCost;
            neighborCost = (u32 *)((u32)neighbor * sizeof(*costs) + (u32)costs);
            oldCost = *neighborCost;
            sum = work.currentWord + step;
            if (sum < oldCost) {
                head = &search->head;
                tail = &search->tail;
                if (oldCost != ~0U)
                    func_001079EC(queue, head, neighbor, oldCost);
                func_00107850(queue, head, tail, neighbor, sum);
                /* Retail reloads the current cost after the queue calls. */
                *neighborCost = *currentCost + step;
                predecessors[neighbor] = current;
            }
        }

        if (current == search->goal_cell)
            goto reached_goal;
        indexOrNext.next = func_00107C58(queue, &search->head);
        if (indexOrNext.next == -1)
            goto queue_empty;
        {
            s32 countdown = D_801E8670;
            search->current_cell = indexOrNext.next;
            --countdown;
            D_801E8670 = countdown;
            if (countdown == 0) {
                /* This disjoint exit phase keeps the reset local in KMC,
                 * while the shared -1 remains eligible for rematerialization. */
                cellOrReset.reset = 0x5A;
                D_801E8670 = cellOrReset.reset;
                return 0;
            }
        }
        continue;
reached_goal:
        search->in_progress = 0;
        D_801E8670 = 0x5A;
        return 1;
queue_empty:
        search->in_progress = 0;
        D_801E8670 = 0x5A;
        return 1;
    }
}
