#include "common/types.h"
#include "game/map_unit.h"

extern float D_801F0D98, D_801F0D9C, D_801F0DA0, D_801F0DA4;
extern s32 D_801F0DA8, D_801F0DAC;
extern u8 D_800E7AC3, D_8018F481;
extern u8 *D_801F361C;
extern u16 D_801F36D8[][32];
extern void func_0013A558(u8, u8, u8 *, u8 *);
extern void func_0013AA40(u8, u8, u8 *, u8 *);
extern void func_0013B350(u8, u8, u8 *, u8 *);

static __inline__ s32 checked_cell(s32 kind, s32 tile, s32 cell)
{
    if (D_801F36D8[kind][tile] == 0xFFFF || ((tile == 2) | (tile == 10)) || tile == 0x17)
        return -1;
    return cell;
}

s32 stage_map_check_cell_passable(float x, float z, s32 index)
{
    u8 result[2];
    s32 column, row, cell, kind, stage;
    s32 tile;
    MapUnit *unit;
    u8 *selector, *map;
    if (x <= D_801F0D98)
        goto early_out;
    if (D_801F0DA0 <= x || z <= D_801F0D9C || D_801F0DA4 <= z)
        return -1;
    unit = g_map_unit_ptrs[index];
    kind = unit->unit_kind;
    if (kind == 1)
        kind = 2;
    row = (s32)((z - D_801F0D9C) * D_801F0DAC / (D_801F0DA4 - D_801F0D9C));
    column = (s32)((x - D_801F0D98) * D_801F0DA8 / (D_801F0DA0 - D_801F0D98));
    cell = row * D_801F0DA8 + column;
    selector = &D_800E7AC3;
    map = *(u8 **)((u32)selector - *selector * -4 - 0x33);
    tile = map[cell];
    if (D_801F361C && unit->unit_kind != 1) {
        u8 region;
        stage = D_8018F481;
        if ((u8)stage == 0x27) {
            region = D_801F361C[row * 64 + column];
            if (region >= 10)
                return -2;
            func_0013A558(D_801F361C[unit->map_cell], region, &result[0], &result[1]);
        } else if ((u32)(stage - 0x2F) < 2 || (u32)(stage - 0x3C) < 2) {
            region = D_801F361C[row * 64 + column];
            if (region >= 19)
                return -2;
            func_0013AA40(D_801F361C[unit->map_cell], region, &result[0], &result[1]);
        } else if ((u8)stage == 0x33) {
            region = D_801F361C[row * 64 + column];
            if (region >= 10)
                return -2;
            func_0013B350(D_801F361C[unit->map_cell], region, &result[0], &result[1]);
        } else
            goto check_tile;
        if (!result[1])
            return -1;
    }
    goto check_tile;
early_out:
    return -1;
check_tile:
    return checked_cell(kind, tile, cell);
}
