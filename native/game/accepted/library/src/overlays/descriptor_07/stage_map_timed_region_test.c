/*
 * Test whether a map position falls on a timed region tile.
 * Convert X and Z to a cell in the 64 by 64 grid at D_801F361C
 * and check the tile IDs for the current stage.
 */
#include "common/types.h"
extern s32 func_00131984(void);
extern float D_801F0D98, D_801F0D9C, D_801F0DA0, D_801F0DA4;
extern u8 *D_801F361C, D_8018F481;

s32 func_0013A268(float x, float z)
{
    s32 result = 0;
    s32 column, row;
    u8 tile;

    if (!func_00131984())
        return 0;
    row = (s32)((z - D_801F0D9C) * 64.0f / (D_801F0DA4 - D_801F0D9C));
    column = (s32)((x - D_801F0D98) * 64.0f / (D_801F0DA0 - D_801F0D98));
    tile = D_801F361C[row * 64 + column];
    switch (D_8018F481) {
    case 0x27:
        switch (tile) {
        case 2: case 3: case 5: case 6: case 7: case 8:
            result = 1;
        }
        break;
    case 0x2F: case 0x30: case 0x3C: case 0x3D:
        switch (tile) {
        case 2: case 3: case 5: case 6: case 7: case 8: case 9:
        case 10: case 12: case 13: case 14: case 15: case 16: case 17:
            result = 1;
        }
        break;
    case 0x33:
        switch (tile) {
        case 2: case 3: case 4: case 5: case 7: case 8:
            result = 1;
        }
    }
    return result;
}
