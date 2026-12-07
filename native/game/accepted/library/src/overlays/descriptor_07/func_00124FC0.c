#include "common/types.h"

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

    if (row >= 1) {
        if (column >= 3)
            grid[row * 64 + column - 1 * 64 - 3] = 1;
        if (column >= 2)
            grid[row * 64 + column - 1 * 64 - 2] = 1;
        if (column >= 1)
            grid[row * 64 + column - 1 * 64 - 1] = 1;
        grid[row * 64 + column - 1 * 64] = 1;
        if (column < 63)
            grid[row * 64 + column - 1 * 64 + 1] = 1;
        if (column < 62)
            grid[row * 64 + column - 1 * 64 + 2] = 1;
        if (column < 61)
            grid[row * 64 + column - 1 * 64 + 3] = 1;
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
            grid[row * 64 + column + 1 * 64 - 3] = 1;
        if (column >= 2)
            grid[row * 64 + column + 1 * 64 - 2] = 1;
        if (column >= 1)
            grid[row * 64 + column + 1 * 64 - 1] = 1;
        grid[row * 64 + column + 1 * 64] = 1;
        if (column < 63)
            grid[row * 64 + column + 1 * 64 + 1] = 1;
        if (column < 62)
            grid[row * 64 + column + 1 * 64 + 2] = 1;
        if (column < 61)
            grid[row * 64 + column + 1 * 64 + 3] = 1;
    }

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
