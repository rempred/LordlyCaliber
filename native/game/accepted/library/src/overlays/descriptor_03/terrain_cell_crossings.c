/*
 * Split a terrain trace at cell edges and diagonal crossings.
 * Use D_801AC450 to choose the row offset and triangle for each piece.
 */
#include "common/types.h"

#include "game/ovl03_map_data.h"
extern Ovl03Crossing D_801AC450[6];

extern float D_801AD588, D_801AD58C, D_801AD590, D_801AD594;
extern s32 func_000f4800(float x0, float y0, float z0, float x1, float y1, float z1,
                        s32 gridX, s32 gridZ, s32 triangle, float hit[3]);

/* The same four cell crossings are used with either horizontal axis leading. */
s32 func_000f44b4(u8 reverse, float major, float minor, float endMajor, float endMinor,
                  s32 cellMajor, s32 cellMinor, u8 *triangleList, u8 *crossings, float output[3])
{
    float *hit = output;
    u8 *crossing = crossings;
    float nextMajor = 0.0f, nextMinor = 0.0f;
    u8 *triangles = triangleList;
    do {
        u8 entry = *triangles;
        s8 delta;
        if (entry == 255) break;
        delta = D_801AC450[entry].delta;
        switch (*crossing) {
        case 0:
            nextMajor = endMajor;
            nextMinor = endMinor;
            break;
        case 1:
            nextMajor = cellMajor;
            nextMinor = D_801AD588 * nextMajor + D_801AD58C;
            break;
        case 2:
            nextMinor = cellMinor + delta;
            nextMajor = (nextMinor - D_801AD58C) / D_801AD588;
            break;
        case 3:
            nextMajor = cellMajor + 1;
            nextMinor = D_801AD588 * nextMajor + D_801AD58C;
            break;
        case 4:
            nextMinor = cellMinor + delta + 1;
            nextMajor = (nextMinor - D_801AD58C) / D_801AD588;
            break;
        case 5:
            nextMinor = cellMinor + delta - cellMajor;
            nextMajor = (nextMinor - D_801AD58C) / (D_801AD588 - 1.0f);
            nextMinor += nextMajor;
            break;
        }
        if (!reverse) {
            if ((major != nextMajor) | (minor != nextMinor)) {
                if (func_000f4800(major, D_801AD590 * major + D_801AD594, minor,
                                 nextMajor, D_801AD590 * nextMajor + D_801AD594, nextMinor,
                                 cellMajor, cellMinor + delta, D_801AC450[entry].triangle, hit)) return 1;
            }
        } else {
            if ((major != nextMajor) | (minor != nextMinor)) {
                if (func_000f4800(minor, D_801AD590 * major + D_801AD594, major,
                                 nextMinor, D_801AD590 * nextMajor + D_801AD594, nextMajor,
                                 cellMinor + delta, cellMajor, (s8)(D_801AC450[entry].triangle ^ 1), hit)) return 1;
            }
        }
        major = nextMajor;
        minor = nextMinor;
        crossing++;
        triangles++;
    } while ((s32)crossing < (s32)(crossings + 4));
    return 0;
}
