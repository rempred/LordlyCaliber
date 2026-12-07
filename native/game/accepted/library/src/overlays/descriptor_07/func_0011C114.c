#include "game/stage_map_draw.h"
#include "game/stage_map_dialog_calls.h"
#include "game/stage_map_selection.h"
#include "game/runtime_unit_source.h"
#include "game/unit_record_lookup.h"

#include "common/types.h"
#include "game/unit_cleanup.h"

typedef float f32;
typedef struct Q7Unit Q7Unit;

#define FIELD(p, type, offset) (*(type *)((u32)(p) + (offset)))
extern s32 D_801F0DF8[];
extern s32 D_801F0DE0, D_801F0DE8;
extern s32 D_801F3658, D_801F0BA8, D_801F0E04, D_801F0E00;

extern Q7Unit *D_801F0CB0[];
extern u8 D_801F365D, D_801F3680, D_801F3674;
extern u8 D_800E9C16;
extern u16 D_801F36D0;
extern s32 D_801F36C4[];
extern f32 D_801F0D98, D_801F0D9C, D_801F0DA0, D_801F0DA4;
extern void *D_8018F500;
extern u8 D_801971F2[], D_80193BD1[];
extern void func_0011D8D4(s32);
extern void func_00131050(void);
extern s32 func_801DCF90(void *);
extern void func_0013A3D8(Q7Unit *, s32);

extern u8 D_80213780, D_80213781;
extern u8 D_80213782;
extern u8 D_801F1077[], D_801F3600;
extern f32 D_801F0DC8, D_801F0DCC, D_801F0DD0, D_801F3A38;
extern void *D_8018F58C;
extern s32 D_801F0DF4;
extern u8 D_800E7AC2[], D_800E7AC3;
extern const double D_801EE410;
int func_801DD280(u32);
int func_801DD208(void);
f32 hypotf(f32, f32);

#define COUNT(unit) FIELD(unit, u8, 0x20)
#define TERRAIN FIELD(unit, u8, 0xBD + COUNT(unit))
#define GRID(value, low, high, extent) (((value) - (low)) * (extent) / ((high) - (low)))

typedef struct { f32 value; } CoordinateWord;

/* The camera call passes the third coordinate in an integer argument register. */
#define CURSOR_COMPONENT(symbol) (((CoordinateWord *)&(symbol))->value)

void func_0011C114(void)
{
    Q7Unit *unit = D_801F0CB0[D_801F3658];
    Q7Unit *other;
    s32 selected, dialog_offset;
    void *camera;
    u32 flags, clear_mask;
    f32 point[4];
    f32 location[4];

    if (D_801F0DF8[0] == 0) {
        u32 point_offset;
        f32 row, column;
        u8 *indices, first, second;
        u8 **layers, *primary, *alternate, *cell, *terrain;

        D_801F0DE8 = 3;
        func_0010D484(CURSOR_COMPONENT(D_801F0DC8), CURSOR_COMPONENT(D_801F0DCC),
                      CURSOR_COMPONENT(D_801F0DD0), D_8018F58C, 24);
        D_801F36C4[COUNT(unit)] = D_801F0DF4;
        point_offset = COUNT(unit) * 12;
        FIELD(unit, f32, 0x28 + point_offset) = (*(float *)0x801F0DC8u);
        point_offset = COUNT(unit) * 12;
        FIELD(unit, f32, 0x30 + point_offset) = (*(float *)0x801F0DD0u);
        point_offset = COUNT(unit) * 12;
        FIELD(unit, f32, 0x2C + point_offset) = (*(float *)0x801F0DCCu);
        row = GRID(D_801F0DD0, D_801F0D9C, D_801F0DA4, 256.0f);
        column = GRID(D_801F0DC8, D_801F0D98, D_801F0DA0, 256.0f);
        indices = D_800E7AC2;
        first = *indices;
        second = D_800E7AC3;
        layers = (u8 **)((u32)indices - 0x32);
        primary = layers[first];
        alternate = layers[second];
        cell = primary + (((u32)(s32)row << 8) + (s32)column);
        terrain = (u8 *)unit + COUNT(unit) + 0xBD;
        *terrain = func_801DD280(*cell) ? alternate[D_801F0DF4] : *cell;
        if (D_801F0BA8 != -1) {
            func_0012EA80_row(D_801F0BA8, location);
            if (hypotf(D_801F0DC8 - location[0], D_801F0DD0 - location[2]) <
                D_801F3A38 * D_801EE410)
                TERRAIN = 15;
        } else if (TERRAIN == 15) {
            TERRAIN = func_801DD208() ? 11 : 3;
        }
        ++COUNT(unit);
        FIELD(unit, u32, 0) &= ~4;
        FIELD(unit, u32, 0) &= ~0x200;
        D_801F1077[COUNT(unit)] = 0;
        return;
    }

    D_801F365D |= 1;
    if (D_801F0DF8[0] == 1) {
        func_0010D484(CURSOR_COMPONENT(D_801F0DC8), CURSOR_COMPONENT(D_801F0DCC),
                      CURSOR_COMPONENT(D_801F0DD0), D_8018F58C, 24);
        return;
    }
    if (!D_80213780)
        return;
    switch (D_80213781) {
    case 255:
        D_801F0DE0 = 1;
        D_801F365D &= 0xFE;
        return;
    case 0:
        break;
    default:
        return;
    }
    other = D_801F0CB0[D_80213782];
    point[0] = FIELD(other, f32, 8);
    point[1] = FIELD(other, f32, 12);
    point[2] = FIELD(other, f32, 16);
    if (D_80213782 != D_801F3658)
        goto append_other;
    if (FIELD(unit, u32, 0) & 0x40)
        goto bit40;
    selected = (u8)func_801E5730(unit);
    if (selected == 0)
        goto reset_unit;
    if (D_800E9C16 == 2) {
        u32 source_byte;
        D_801F0DE0 = 45;
        D_801F0DE8 = 0;
        D_801F36D0 = 366;
        D_8018F500 = func_0012E7E8(unit);
        D_801F3680 = 14;
        D_801F365D |= 1;
        source_byte = FIELD(unit, u8, 4);
        D_801F0E04 = selected;
        D_801F0E00 = source_byte;
        func_00131050();
        dialog_offset = func_801DCF90(unit);
        func_000ec838(0, (u16)(D_801F36D0 + dialog_offset), 160, 120, 160, 50,
                     D_80193BD1[D_801971F2[FIELD(unit, u8, 4) * 25] * 56], 0, 0);
        return;
    }
    if (D_800E9C16 == 1) {
        u32 source_byte;
        D_801F0DE0 = 9;
        D_801F0DE8 = 0;
        D_801F36D0 = 44;
        D_8018F500 = func_0012E7E8(unit);
        D_801F3680 = 14;
        D_801F3674 = 2;
        D_801F365D |= 1;
        source_byte = FIELD(unit, u8, 4);
        D_801F0E04 = selected;
        D_801F0E00 = source_byte;
        return;
    }
    func_0013A3D8(unit, FIELD(unit, u8, 0x7F));
    func_001072B8(unit);
    FIELD(unit, u8, 0x90) = 0;
    FIELD(unit, u8, 0x92) = 0;
    FIELD(unit, u8, 0x91) = 0;
    FIELD(unit, s32, 0x84) = -1;
    FIELD(unit, s32, 0x80) = -1;
    FIELD(unit, u32, 0) &= ~0x800000;
    return;

reset_unit:
    func_0011D8D4(0);
    return;

bit40:
    FIELD(unit, u8, 0xB5) = 0xFF;
    D_801F365D |= 1;
    D_801F0E00 = D_801F3658;
    D_801F0E04 = func_0012E968(unit);
    func_0011D8D4(0);
    return;

append_other:
    {
        f32 grid_row, grid_column;
        s32 picked;
        u32 coordinate_offset, byte_index;

        grid_row = GRID(FIELD(other, f32, 0x10), D_801F0D9C, D_801F0DA4, 64.0f);
        grid_column = GRID(FIELD(other, f32, 8), D_801F0D98, D_801F0DA0, 64.0f);
        D_801F36C4[COUNT(unit)] = ((u32)(s32)grid_row << 6) + (s32)grid_column;
        coordinate_offset = COUNT(unit) * 12;
        FIELD(unit, f32, 0x28 + coordinate_offset) = point[0];
        coordinate_offset = COUNT(unit) * 12;
        FIELD(unit, f32, 0x2C + coordinate_offset) = point[1];
        coordinate_offset = COUNT(unit) * 12;
        FIELD(unit, f32, 0x30 + coordinate_offset) = point[2];
        byte_index = COUNT(unit);
        FIELD(unit, u8, 0xBD + byte_index) = ((struct { u8 id; } *)&D_80213782)->id + 64;
        ++COUNT(unit);
        picked = D_80213782;
        clear_mask = ~0x200u;
        flags = FIELD(unit, u32, 0) | 4;
        /* Keep the camera read between the two flag operations. */
        do {
            camera = D_8018F58C;
        } while (0);
        flags &= clear_mask;
        FIELD(unit, u32, 0) = flags;
        FIELD(unit, s32, 0x80) = picked;
        D_801F0DE0 = 1;
        D_801F0DE8 = 3;
        {
            u32 last_point_offset = (COUNT(unit) - 1) * 12;
            func_0010D484(FIELD(unit, f32, 0x28 + last_point_offset),
                          FIELD(unit, f32, 0x2C + last_point_offset),
                          FIELD(unit, f32, 0x30 + last_point_offset), camera, 24);
        }
    }
    D_801F0DF8[0] = 0;
    D_801F3600 = 1;
    D_801F1077[COUNT(unit)] = 0;
}
