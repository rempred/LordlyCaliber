/*
 * Select a free timed region slot for a unit on a qualifying tile.
 * Check stage flags and terrain height, then encode the tile variant
 * and the one-based slot in the request value.
 */
#include "game/ovl03_terrain_height.h"
#include "common/types.h"
#include "game/stage_map_selection.h"

typedef struct {
    u8 pad00[8];
    float x, y, z;
    s32 tile_offset;
} UnitPosition;
extern u8 D_8018F481, D_800E7AB9[];
extern u8 *D_801F361C;
extern s8 D_801F1039[];
extern s32 func_0005c110(s32 flag);

#define SELECT_SLOT(first_tile, slot, flag) do { \
    if (D_801F1039[slot] == -1) { \
        u8 variant = (tile - (first_tile)) * 16; \
        if (!func_0005c110(flag)) result = variant + (slot) + 1; \
    } \
} while (0)

#define HEIGHT_DELTA(unit) ((unit)->y - func_000F315C(D_800E7AB9[0], (unit)->x, (unit)->z))

s32 func_00139E70(void *unit_data)
{
    UnitPosition *unit = unit_data;
    s32 stage = D_8018F481;
    u8 tile;
    s32 result = 0;
    if (!((u8)stage == 0x27 || (u32)(stage - 0x2f) < 2 ||
          (u32)(stage - 0x3c) < 2 || (u8)stage == 0x33))
        return 0;
    tile = D_801F361C[unit->tile_offset];
    switch (D_8018F481) {
    case 0x27:
        switch (tile) {
        case 2:
        case 3:
            SELECT_SLOT(2, 0, 1);
            break;
        case 5:
        case 6:
            SELECT_SLOT(5, 1, 2);
            break;
        case 7:
        case 8:
            SELECT_SLOT(7, 2, 3);
            break;
        }
        break;
    case 0x2f:
    case 0x30:
    case 0x3c:
    case 0x3d:
        switch (tile) {
        case 2:
        case 3:
            SELECT_SLOT(2, 0, 4);
            break;
        case 5:
        case 6:
            SELECT_SLOT(5, 1, 5);
            break;
        case 9:
        case 10:
            SELECT_SLOT(9, 2, 7);
            break;
        case 7:
        case 8:
            SELECT_SLOT(7, 3, 6);
            break;
        case 12:
        case 13:
            SELECT_SLOT(12, 4, 8);
            break;
        case 16:
        case 17:
            SELECT_SLOT(16, 5, 10);
            break;
        case 14:
        case 15:
            SELECT_SLOT(14, 6, 9);
            break;
        }
        break;
    case 0x33:
        switch (tile) {
        case 2:
        case 3:
            SELECT_SLOT(2, 0, 11);
            break;
        case 4:
        case 5:
            SELECT_SLOT(4, 1, 12);
            break;
        case 7:
        case 8:
            SELECT_SLOT(7, 2, 13);
            break;
        }
        break;
    }
    if (result != 0 && (HEIGHT_DELTA(unit) > 0 ? HEIGHT_DELTA(unit) : -HEIGHT_DELTA(unit)) >= 0.3f)
        result = 0;
    return (u8)result;
}
