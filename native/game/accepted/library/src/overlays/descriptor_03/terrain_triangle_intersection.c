/*
 * Intersect a segment inside a terrain triangle with its height plane.
 * Reject segments on one side and store a crossing in the hit array.
 */
#include "common/types.h"

extern s32 func_000F3B9C(s32 triangle, s32 x, s32 z, s32 *heights);

static inline s32 min_height(s32 value, s32 limit) { if (value < limit) return value; return limit; }

s32 func_000f4800(float x0, float y0, float z0, float x1, float y1, float z1,
                  s32 gridX, s32 gridZ, s32 triangle, float hit[3])
{
    s32 heights[3], highest, lowest, dx, dz;
    float start, end, product;
    if (triangle == 0) {
        highest = func_000F3B9C(0, gridX, gridZ, heights);
        dx = heights[0] - heights[2];
        dz = heights[2] - heights[1];
    } else {
        highest = func_000F3B9C(1, gridX, gridZ, heights);
        dx = heights[2] - heights[1];
        dz = heights[0] - heights[2];
    }
    highest = heights[highest];
    if (heights[0] < heights[1]) lowest = min_height(heights[0], heights[2]);
    else lowest = min_height(heights[1], heights[2]);
    if ((y0 > highest && y1 > highest) || (y0 < lowest && y1 < lowest)) return 0;
    start = dx * (x0 - gridX) + (y0 - heights[0]) + dz * (z0 - gridZ);
    end = dx * (x1 - gridX) + (y1 - heights[0]) + dz * (z1 - gridZ);
    product = start * end;
    if (product > 0.0f) return 0;
    if (product < 0.0f) {
        float fraction = start / (start - end);
        hit[0] = (x1-x0)*fraction + x0;
        hit[1] = (y1-y0)*fraction + y0;
        hit[2] = (z1-z0)*fraction + z0;
        return 1;
    }
    if (start == 0.0f) {
        hit[0] = x0; hit[1] = y0; hit[2] = z0;
        return 1;
    }
    hit[0] = x1; hit[1] = y1; hit[2] = z1;
    return 1;
}
