/*
 * Stage map avoidance masks for route mode 2. The moving MapUnit points to MovementAux
 * at +0xA0. Its grid at +0x3C holds one byte per cell. The route search skips marked
 * cells even if their terrain is passable.
 *
 * Adjust the distance test in func_00125298 to select which units contribute. Adjust
 * the row spans in func_00124FC0 to change the area around each cell. Allocation uses
 * D_801F0DA8, but the writes below assume a 64 by 64 map.
 */

#include "common/syncprintf.h"
#include "common/types.h"
#include "game/map_unit.h"

typedef float f32;

typedef struct RuntimeUnit RuntimeUnit;

typedef struct MovementAux {
    u8 unk_00[0x3C];
    u8 *grid;
} MovementAux;

/* Two adjacent signed dimension words; no grid capacity is inferred. */
extern s32 D_801F0DA8[2];
extern f32 D_801F3A38;

extern void *resource_alloc(u32 bytes);
extern void *resource_free(void *object);
extern f32 func_0002CB80(f32 first, f32 second);
/* Only the two passed arguments are used here; the return is ignored. */

static const char D_801EE710[32] = "MemError on SetDeadEnd()\n";

const double D_801EE730 = 6.283185307179586;
const double D_801EE738 = 1.0;
const u8 D_801EE740[32] = "MEM Error. (UnitUpdateORG)\n";

/* === Cells around one unit === */

/*
 * Mark up to 37 bytes in grid around the linear cell index. Clip rows and columns
 * independently at the edges. Overlapping masks still store one.
 */
void func_00124FC0(u8 *grid, s32 cell)
{
    s32 column = cell % 64;
    s32 row = cell / 64;

    /* The seven rows span 3, 5, 7, 7, 7, 5 and 3 cells before clipping. */
    if (row >= 3) {
        if (column >= 1)
            grid[row * 64 + column - 3 * 64 - 1] = 1;
        grid[row * 64 + column - 3 * 64] = 1;
        if (column < 63)
            grid[row * 64 + column - 3 * 64 + 1] = 1;
    }

    if (row >= 2) {
        if (column >= 2)
            grid[row * 64 + column - 2 * 64 - 2] = 1;
        if (column >= 1)
            grid[row * 64 + column - 2 * 64 - 1] = 1;
        grid[row * 64 + column - 2 * 64] = 1;
        if (column < 63)
            grid[row * 64 + column - 2 * 64 + 1] = 1;
        if (column < 62)
            grid[row * 64 + column - 2 * 64 + 2] = 1;
    }

    /*
     * The row above, the center and the row below reach three columns to either side.
     * Guard each offset so it cannot wrap to the next row.
     */
    if (row >= 1) {
        if (column >= 3)
            grid[row * 64 + column - 64 - 3] = 1;
        if (column >= 2)
            grid[row * 64 + column - 64 - 2] = 1;
        if (column >= 1)
            grid[row * 64 + column - 64 - 1] = 1;
        grid[row * 64 + column - 64] = 1;
        if (column < 63)
            grid[row * 64 + column - 64 + 1] = 1;
        if (column < 62)
            grid[row * 64 + column - 64 + 2] = 1;
        if (column < 61)
            grid[row * 64 + column - 64 + 3] = 1;
    }

    if (column >= 3)
        grid[row * 64 + column - 3] = 1;
    if (column >= 2)
        grid[row * 64 + column - 2] = 1;
    if (column >= 1)
        grid[row * 64 + column - 1] = 1;
    grid[row * 64 + column] = 1;
    if (column < 63)
        grid[row * 64 + column + 1] = 1;
    if (column < 62)
        grid[row * 64 + column + 2] = 1;
    if (column < 61)
        grid[row * 64 + column + 3] = 1;

    if (row < 63) {
        if (column >= 3)
            grid[row * 64 + column + 64 - 3] = 1;
        if (column >= 2)
            grid[row * 64 + column + 64 - 2] = 1;
        if (column >= 1)
            grid[row * 64 + column + 64 - 1] = 1;
        grid[row * 64 + column + 64] = 1;
        if (column < 63)
            grid[row * 64 + column + 64 + 1] = 1;
        if (column < 62)
            grid[row * 64 + column + 64 + 2] = 1;
        if (column < 61)
            grid[row * 64 + column + 64 + 3] = 1;
    }

    /* The two outer rows on this side narrow to five and then three cells. */
    if (row < 62) {
        if (column >= 2)
            grid[row * 64 + column + 2 * 64 - 2] = 1;
        if (column >= 1)
            grid[row * 64 + column + 2 * 64 - 1] = 1;
        grid[row * 64 + column + 2 * 64] = 1;
        if (column < 63)
            grid[row * 64 + column + 2 * 64 + 1] = 1;
        if (column < 62)
            grid[row * 64 + column + 2 * 64 + 2] = 1;
    }

    if (row < 61) {
        if (column >= 1)
            grid[row * 64 + column + 3 * 64 - 1] = 1;
        grid[row * 64 + column + 3 * 64] = 1;
        if (column < 63)
            grid[row * 64 + column + 3 * 64 + 1] = 1;
    }
}

#define MOVEMENT_AUX(unit) ((MovementAux *)(unit)->runtime_a0[0])

/* === Nearby unit selection === */

/*
 * Replace the unit's old mask. Return 1 even if the new grid stays null because no
 * entry qualifies. Return 0 on allocation failure. In func_00125F84 a marked start can
 * lead to local steering, while a marked goal can make the destination unavailable.
 */
s32 func_00125298(RuntimeUnit *unit)
{
    MapUnit *current = (MapUnit *)unit;
    s32 *list;
    s32 position;
    MapUnit *other;
    u8 *buffer = MOVEMENT_AUX(current)->grid;

    if (buffer != 0) {
        resource_free(buffer);
        MOVEMENT_AUX(current)->grid = 0;
    }
    /* The list at +0xA8 contains indices into g_map_unit_ptrs and ends with -1. */
    list = (s32 *)current->runtime_a0[2];
    position = 0;
    if (list == 0)
        return 1;
    for (;;) {
        s32 index = list[position];
        if (index == -1)
            return 1;
        /*
         * Exclude the explicit target at +0x80, regardless of the acquired pursuit
         * index at +0x84.
         */
        if (index != (s32)current->words_7c[1]) {
            other = g_map_unit_ptrs[index];
            /*
             * Require active, wakeable and bit 0x20. Include units exactly three scale
             * lengths away in the XZ plane.
             */
            if ((other->flags & 0x31) == 0x31) {
                if (func_0002CB80(current->pos[0] - other->pos[0],
                                  current->pos[2] - other->pos[2]) <= D_801F3A38 * 3.0f) {
                    /* Allocate and clear once, on the first qualifying entry. */
                    if (MOVEMENT_AUX(current)->grid == 0) {
                        s32 i;
                        MOVEMENT_AUX(current)->grid = resource_alloc(D_801F0DA8[0] * D_801F0DA8[1]);
                        if (MOVEMENT_AUX(current)->grid == 0) {
                            func_00023940(D_801EE710);
                            return 0;
                        }
                        /* Keep the global product at each guard. GCC forms the
                         * allocation and clear-loop address lifetimes separately. */
                        for (i = 0; i < D_801F0DA8[0] * D_801F0DA8[1]; ++i)
                            MOVEMENT_AUX(current)->grid[i] = 0;
                    }
                    /*
                     * Mark the other unit's cell and its neighbors. The path search
                     * checks this mask before assigning the goal its special base cost.
                     */
                    func_00124FC0(MOVEMENT_AUX(current)->grid, other->map_cell);
                }
            }
        }
        ++position;
    }
}
