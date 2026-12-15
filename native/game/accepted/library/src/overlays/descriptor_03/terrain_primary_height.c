/*
 * Sample the primary HeightGrid at world coordinates X and Z.
 * Interpolate the three corners on the selected side of the cell diagonal
 * and scale the result into the grid's Y range.
 */
#include "common/types.h"
#include "game/stage_map_resources.h"
#include "game/ovl03_terrain_height.h"

typedef struct {
    u16 width;
    u16 depth;
    float minX, maxX, minY, maxY, minZ, maxZ;
} HeightGrid;

typedef struct {
    HeightGrid *grids[10];
    u8 kind;
    u8 pad29[3];
    u8 primaryGrid;
    u8 alternateGrid;
    u8 pad2E[0x7A];
} MapSlot;

extern MapSlot D_800E8328[];
extern u8 D_800E8350[][0xA8];
extern u8 D_800E8354[][0xA8];
extern u8 D_800E8355[][0xA8];
extern float floor_f32(float value);
extern s32 func_000F3704(u16 *grid, s32 x, s32 row);

typedef struct { u16 *samples; } SampleGrid;
static inline s32 sample_corner(SampleGrid block, s32 column, s32 row)
{
    return func_000F3704(block.samples, column, row);
}

float func_000F315C(s32 map, float x, float z)
{
    MapSlot *slot = &D_800E8328[map];
    HeightGrid *grid = slot->grids[D_800E8354[map][0]];
    SampleGrid block;
    s32 column, row;
    float gx, gz, dx, dz, height;
    s32 x0, z0, x1, z1, low, high, third;

    if (!(D_8018F810[D_800E8350[map][0]].flags & 8)) {
        return 0.0f;
    }
    gx = ((x - grid->minX) / (grid->maxX - grid->minX)) * (grid->width - 1);
    gz = ((z - grid->minZ) / (grid->maxZ - grid->minZ)) * (grid->depth - 1);
    block.samples = (u16 *)grid;
    x0 = floor_f32(gx);
    z0 = floor_f32(gz);
    x1 = x0 + 1;
    z1 = z0 + 1;
    low = sample_corner(block, x0, z0);
    high = sample_corner(block, x1, z1);
    dz = gz - z0;
    dx = gx - x0;
    if (dz - dx >= 0.0f) {
        column = x0;
        row = z1;
        third = func_000F3704(block.samples, column, row);
        height = dx * (high - third) - (gz - row) * (low - third) + third;
    } else {
        column = x1;
        row = z0;
        third = func_000F3704(block.samples, column, row);
        height = -(gx - column) * (low - third) + dz * (high - third) + third;
    }
    return (height / 65279.0f) * (grid->maxY - grid->minY) + grid->minY;
}
