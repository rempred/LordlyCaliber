/*
 * Draw one or two tiled passes of an effect model.
 * Reuse the setup list with the alternate segment
 * and a second tile rectangle when segment_18 is present.
 */
#include "game/dispatch_view.h"
#include "game/effect_geometry_e05_internal.h"

#define TILE_COORDS(prefix, x, y) ((prefix) | COMBAT_DRAW_FIELD((u32)(x) << 2, 12, 12) | COMBAT_DRAW_FIELD((u32)(y) << 2, 0, 12))
#define E05_EMIT(a, b) COMBAT_DRAW_PAIR((a), (u32)(b))

void func_00264bb0(E05Object264BB0 *object)
{
    E05_EMIT(0xFA000000, (u32)(object->transform_04->value_40 * 255.0f) & 0xFF);
    guMtxF2L(object->transform_04->matrix, D_801969B0);
    E05_EMIT(0xDA380000, D_801969B0);
    if (object->segment_0C) {
        E05_EMIT(0xE7000000, 0);
        E05_EMIT(0xDB06003C, (u32)object->segment_0C - 0x80000000);
        E05_EMIT(0xE7000000, 0);
        E05_EMIT(0xDE000000, object->list_08);
    }
    E05_EMIT(TILE_COORDS(0xF2000000, object->value_1C, object->value_1E),
             TILE_COORDS(0, object->value_20, object->value_22));
    E05_EMIT(0xE7000000, 0);
    E05_EMIT(0xDB060038, (u32)object->segment_14 - 0x80000000);
    E05_EMIT(0xE7000000, 0);
    E05_EMIT(0xDE000000, 0x0E000000);
    if (object->segment_18) {
        E05_EMIT(0xE7000000, 0);
        E05_EMIT(0xDB06003C, (u32)object->segment_18 - 0x80000000);
        E05_EMIT(0xE7000000, 0);
        E05_EMIT(0xDE000000, object->list_08);
        E05_EMIT(TILE_COORDS(0xF2000000, object->value_24, object->value_26),
                 TILE_COORDS(0, object->value_28, object->value_2A));
        E05_EMIT(0xE7000000, 0);
        E05_EMIT(0xDB060038, (u32)object->segment_14 - 0x80000000);
        E05_EMIT(0xE7000000, 0);
        E05_EMIT(0xDE000000, 0x0E000000);
    }
    E05_EMIT(0xD8380002, 0x40);
    D_801969B0++;
}

#undef E05_EMIT
#undef TILE_COORDS

s32 func_00264f24(u8 *input)
{
    void *object = input + 0x18;
    func_002639E0(object);
    func_00264bb0(object);
    return 0;
}

s32 func_00264f58(u8 *input)
{
    void *object = input + 0x18;
    func_002639E0(object);
    COMBAT_DRAW_PAIR(0xD9FFFFFF, 0x400);
    func_00264bb0(object);
    return 0;
}
