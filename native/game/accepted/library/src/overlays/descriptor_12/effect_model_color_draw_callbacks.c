/*
 * Draw transformed effect models with a choice of plain,
 * alpha or RGBA setup. The three callbacks share the matrix
 * and segmented display list code in func_002673F0.
 */
#include "game/effect_setup_lists.h"
#include "game/dispatch_view.h"
#include "game/effect_geometry_e05_internal.h"

void func_002673F0(E05Object2673F0 *object)
{
    guMtxF2L(object->value_04, D_801969B0);
    COMBAT_DRAW_PAIR(0xDA380000, (u32)D_801969B0);
    if (object->value_0C) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xDB06003C, (u32)object->value_0C - (1u << 31));
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xDE000000, (u32)object->value_08);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDB060038, (u32)object->value_14 - (1u << 31));
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDE000000, 0x0E000000);
    COMBAT_DRAW_PAIR(0xD8380002, 64);
    D_801969B0++;
}

s32 func_0026756C(u8 *object)
{
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_802205B0);
    func_002673F0((E05Object2673F0 *)(object + 0x18));
    return 0;
}

s32 func_002675B4(E05Object2675B4 *object)
{
    E05Object2673F0 *embedded = (E05Object2673F0 *)&object->unknown_00[0x18];

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_802205D0);
    COMBAT_DRAW_PAIR(0xFA000000, (u32)(object->value_1C->value_40 * 255.0f) & 255);
    func_002673F0(embedded);
    return 0;
}

s32 func_00267668(E05Object267668 *object)
{
    E05Object2673F0 *embedded = (E05Object2673F0 *)&object->unknown_00[0x18];

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_802205F0);
    COMBAT_DRAW_PAIR(0xFA000000, COMBAT_DRAW_FIELD(object->value_30, 24, 8) |
                     COMBAT_DRAW_FIELD(object->value_32, 16, 8) |
                     COMBAT_DRAW_FIELD(object->value_34, 8, 8) |
                     ((u32)(object->value_1C->value_40 * 255.0f) & 255));
    func_002673F0(embedded);
    return 0;
}
