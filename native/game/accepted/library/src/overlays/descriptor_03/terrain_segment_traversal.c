/*
 * Trace a line segment through the terrain grid for map picking.
 * Step along the dominant horizontal axis and stop at the first triangle hit.
 */
#include "game/ovl03_terrain_height.h"
#include "common/types.h"

extern float floor_f32(float x), ceil_f32(float x);
extern float __builtin_fabsf(float x);
extern float D_801AD584, D_801AD588, D_801AD58C, D_801AD590, D_801AD594;
extern u8 D_801AC360[2][2][3][4], D_801AC390[2][2][3][4];
extern u8 D_801AC3C0[2][3][4], D_801AC3D8[2][3][4];
extern u8 D_801AC3F0[2][3][2][4], D_801AC420[2][3][2][4];
extern s32 func_000F4AA4(float x, float z);
extern s32 func_000f44b4(u8 reverse, float major, float minor, float endMajor, float endMinor,
                        s32 cellMajor, s32 cellMinor, u8 *triangles, u8 *crossings, float hit[3]);

s32 func_000F3EB0(float x0, float y0, float z0, float x1, float y1, float z1, float hit[3])
{
    u8 reverse = 0;
    s32 decreasing = 0, cell, row, delta, i, count;
    float prevX, prevZ, nextX, nextZ;
    if (__builtin_fabsf(z1 - z0) > __builtin_fabsf(x1 - x0)) {
        reverse = 1;
        nextX = x0;
        x0 = z0;
        z0 = nextX;
        nextX = x1;
        x1 = z1;
        z1 = nextX;
    }
    D_801AD588 = (z1 - z0) / (x1 - x0);
    D_801AD58C = z0 - D_801AD588 * x0;
    D_801AD590 = (y1 - y0) / (x1 - x0);
    D_801AD594 = y0 - D_801AD590 * x0;
    if (x0 <= x1) {
        if (x0 < 0.0f) { x0 = 0.0f; z0 = D_801AD58C; }
        if (x1 > D_801AD584) { x1 = D_801AD584; z1 = D_801AD588 * x1 + D_801AD58C; }
    } else {
        decreasing = 1;
        if (x1 < 0.0f) { x1 = 0.0f; z1 = D_801AD58C; }
        if (x0 > D_801AD584) { x0 = D_801AD584; z0 = D_801AD588 * x0 + D_801AD58C; }
    }
    if (!decreasing) prevX = nextX = ceil_f32(x0);
    else prevX = nextX = floor_f32(x0);
    prevZ = D_801AD588 * nextX + D_801AD58C;
    nextZ = prevZ;
    if (nextX != x0) {
        delta = (s32)floor_f32(nextZ) - (s32)floor_f32(z0);
        if (func_000f44b4(reverse, x0, z0, nextX, nextZ, (s32)floor_f32(x0), (s32)floor_f32(z0),
                          D_801AC360[decreasing][func_000F4AA4(x0, z0)][delta + 1],
                          D_801AC390[decreasing][func_000F4AA4(x0, z0)][delta + 1], hit)) {
            return 1;
        }
    }
    cell = nextX;
    row = nextZ;
    if (!decreasing) {
        count = (s32)floor_f32(x1) - cell;
        for (i = 0; i < count; i++) {
            nextX = (float)cell + 1.0f;
            nextZ = D_801AD588 * nextX + D_801AD58C;
            delta = (s32)floor_f32(nextZ) - row;
            if (func_000f44b4(reverse, prevX, prevZ, nextX, nextZ, cell, row,
                              (D_801AC3C0[decreasing] + 1)[delta], (D_801AC3D8[decreasing] + 1)[delta], hit)) {
                return 1;
            }
            prevX = nextX;
            prevZ = nextZ;
            cell++;
            row += delta;
        }
    } else {
        count = cell - (s32)ceil_f32(x1);
        cell--;
        for (i = 0; i < count; i++) {
            nextX = cell;
            nextZ = D_801AD588 * nextX + D_801AD58C;
            delta = (s32)floor_f32(nextZ) - row;
            if (func_000f44b4(reverse, prevX, prevZ, nextX, nextZ, cell, row,
                              (D_801AC3C0[decreasing] + 1)[delta], (D_801AC3D8[decreasing] + 1)[delta], hit)) {
                return 1;
            }
            prevX = nextX;
            prevZ = nextZ;
            cell--;
            row += delta;
        }
    }
    if (prevX != x1) {
        float endpointRow = floor_f32(z1);
        s32 side = func_000F4AA4(x1, z1);
        delta = ((s32)endpointRow - row + 1) * 2 + side;
        if (func_000f44b4(reverse, prevX, prevZ, x1, z1, cell, row,
                          (u8 *)D_801AC3F0 + decreasing * 24 + delta * 4,
                          (u8 *)D_801AC420 + decreasing * 24 + delta * 4, hit)) {
            return 1;
        }
    }
    return 0;
}
