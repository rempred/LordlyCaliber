#include "game/map_unit.h"
#include "movement_config.h"
extern int lc_movement_kind(unsigned int);
extern int lc_movement_rule(unsigned int, unsigned int);
extern int lc_movement_profile_selector(unsigned int, int);
extern unsigned char lc_movement_raw(int, int);
extern float lc_movement_factor(unsigned int, float, int);
typedef float f32;
typedef double f64;

extern u8 D_800E7AC3;
extern f32 D_801F0D98;
extern f32 D_801F0D9C;
extern f32 D_801F0DA0;
extern f32 D_801F0DA4;
extern f64 D_801EE820;
extern u16 D_801F36D8[];
extern u8 D_801EB520[];
extern f32 func_801B2708(MapUnit *unit, f32 field08, f32 field10);
extern f32 func_800907F0(f32 value);
extern f32 func_8009CE20(f32 value);

/* Flat views express the observed strides without imposing a column domain
   or a capacity on either byte map. */
#define CELL_AVAILABLE() (D_801F36D8[((u32)unit->unit_kind << 5) + lookup[cell]] != 0xFFFF && D_801EB520[((u32)lookup[unit->map_cell] << 5) + lookup[cell]] == 0)

s32 func_001284C4(MapUnit *unit, f32 *output08, f32 *output10)
{
    s32 adjustment = !(unit->flags & 8) ? 5 : 0;
    f32 query = func_801B2708(unit, unit->pos[0], unit->pos[2]);
    f64 wide;
    f32 angle;
    f32 step08;
    f32 step10;
    f32 test08;
    f32 numeric_value;
    f32 sine08;
    s32 outside;
    s32 column;
    s32 row;
    u32 cell;
    u32 selector_address;
    u8 *lookup;

    wide = (f64)(unit->float_94 + unit->float_94);
    wide *= D_801EE820;
    angle = (f32)wide;
    sine08 = func_800907F0(angle);
    /* These real values both use F4 in retail. The scale is finished
       before the cosine call; no old value is kept across that call. */
    numeric_value = 0.00390625f;
    step08 = sine08 * (lc_movement_factor((u32)unit->unit_kind, query + 16.0f, 0) * numeric_value / (f32)(adjustment + 17));
    step10 = func_8009CE20(angle) * step08;
    outside = 1;
    {
    f32 candidate08;
    f32 raw10;
    f32 candidate10;
    candidate08 = unit->pos[0] + step08;
    numeric_value = D_801F0D98;
    raw10 = unit->pos[2];
    candidate10 = raw10 - step10;

    if (numeric_value < candidate08 && candidate08 < D_801F0DA0 &&
        D_801F0D9C < candidate10 && candidate10 < D_801F0DA4)
        outside = 0;
    }

    cell = 0;
    if (outside == 0) {
        f32 grid08 = ((unit->pos[0] + step08) - D_801F0D98) * 64.0f /
                     (D_801F0DA0 - D_801F0D98);
        f32 grid10 = ((unit->pos[2] - step10) - D_801F0D9C) * 64.0f /
                     (D_801F0DA4 - D_801F0D9C);
        column = (s32)grid08;
        row = (s32)grid10;
        cell = ((u32)row << 6) + (u32)column;
    } else {
        row = 0;
        column = 0;
    }
    selector_address = (u32)&D_800E7AC3;
    /* The byte scale is -1020..0; subtracting it keeps the real base
       operand first through the pinned compiler's combining pass. */
    selector_address -= (s32)*(u8 *)selector_address * -4;
    lookup = *(u8 **)(selector_address - 0x33);
    if (outside == 0) {
        s32 inside = (((u32)column < 64) & (row >= 0)) && row < 64;
        if (inside != 0) {
        u32 row_index = (u32)unit->unit_kind;
        u32 row_base = (u32)D_801F36D8;
        u16 *row_data = (u16 *)(row_base + (row_index << 6));
        u8 map_column = lookup[cell];
        if (row_data[map_column] != 0xFFFF) {
            u8 *map_row = D_801EB520 + ((u32)lookup[unit->map_cell] << 5);
            if (map_row[map_column] == 0) {
        *output08 = unit->pos[0] + step08;
        *output10 = unit->pos[2] - step10;
        return 1;
            }
        }
        }
    }

    test08 = unit->pos[0] + step10;
    {
        f32 grid08 = (test08 - D_801F0D98) * 64.0f / (D_801F0DA0 - D_801F0D98);
        f32 grid10 = ((unit->pos[2] + step08) - D_801F0D9C) * 64.0f /
                     (D_801F0DA4 - D_801F0D9C);
        column = (s32)grid08;
        row = (s32)grid10;
        cell = ((u32)row << 6) + (u32)column;
    }
    outside = (((u32)column < 64) & (row >= 0)) && row < 64;
    if (outside != 0) {
        u32 row_index = (u32)unit->unit_kind;
        u32 row_base = (u32)D_801F36D8;
        u16 *row_data = (u16 *)(row_base + (row_index << 6));
        u8 map_column = lookup[cell];
        if (row_data[map_column] != 0xFFFF) {
            u8 *map_row = D_801EB520 + ((u32)lookup[unit->map_cell] << 5);
            if (map_row[map_column] == 0) {
        *output08 = test08;
        *output10 = unit->pos[2] + step08;
        return 1;
            }
        }
    }

    step10 = unit->pos[0] - step10;
    {
        f32 grid08 = (step10 - D_801F0D98) * 64.0f / (D_801F0DA0 - D_801F0D98);
        f32 grid10 = ((unit->pos[2] - step08) - D_801F0D9C) * 64.0f /
                     (D_801F0DA4 - D_801F0D9C);
        column = (s32)grid08;
        row = (s32)grid10;
        cell = ((u32)row << 6) + (u32)column;
    }
    outside = (((u32)column < 64) & (row >= 0)) && row < 64;
    if (outside != 0) {
        u32 row_index = (u32)unit->unit_kind;
        u32 row_base = (u32)D_801F36D8;
        u16 *row_data = (u16 *)(row_base + (row_index << 6));
        u8 map_column = lookup[cell];
        if (row_data[map_column] != 0xFFFF) {
            u8 *map_row = D_801EB520 + ((u32)lookup[unit->map_cell] << 5);
            if (map_row[map_column] == 0) {
        *output08 = step10;
        *output10 = unit->pos[2] - step08;
        return 1;
            }
        }
    }
    *output08 = unit->pos[0];
    *output10 = unit->pos[2];
    return 0;
}
