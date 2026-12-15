/*
 * Draw a model with separate texture bounds for each pass.
 * When segment_1C is present, use a second setup
 * list and render mode before repeating the geometry.
 */
#include "game/dispatch_view.h"
#include "game/effect_geometry_e05_internal.h"
#include "game/resource_dispatcher_types.h"

#define E05_EMIT(a, b) COMBAT_DRAW_PAIR((a), (u32)(b))
#define TILE_COORD(value) (((u32)(value) << 2) & 0xFFF)

void func_00264770(E05Object264770 *object)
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
    E05_EMIT(0xF2000000 | (TILE_COORD(object->value_20) << 12) | TILE_COORD(object->value_22),
             (TILE_COORD(object->value_24) << 12) | TILE_COORD(object->value_26));
    E05_EMIT(0xE7000000, 0);
    E05_EMIT(0xDB060038, (u32)object->segment_14 - 0x80000000);
    E05_EMIT(0xE7000000, 0);
    E05_EMIT(0xDE000000, 0x0E000000);
    if (object->segment_1C) {
        E05_EMIT(0xE7000000, 0);
        E05_EMIT(0xE200001C, 0x00404340);
        E05_EMIT(0xE7000000, 0);
        E05_EMIT(0xDB06003C, (u32)object->segment_1C - 0x80000000);
        E05_EMIT(0xE7000000, 0);
        E05_EMIT(0xDE000000, object->list_18);
        E05_EMIT(0xF2000000 | (TILE_COORD(object->value_28) << 12) | TILE_COORD(object->value_2A),
                 (TILE_COORD(object->value_2C) << 12) | TILE_COORD(object->value_2E));
        E05_EMIT(0xE7000000, 0);
        E05_EMIT(0xDB060038, (u32)object->segment_14 - 0x80000000);
        E05_EMIT(0xE7000000, 0);
        E05_EMIT(0xDE000000, 0x0E000000);
    }
    E05_EMIT(0xD8380002, 0x40);
    D_801969B0++;
}

#undef TILE_COORD
#undef E05_EMIT

s32 func_00264b1c(u8 *input)
{
    void *object = input + 0x18;
    func_002639E0(object);
    func_00264770(object);
    return 0;
}

s32 func_00264b50(u8 *input)
{
    void *object = input + 0x18;
    func_002639E0(object);
    COMBAT_DRAW_PAIR(0xD9FFFFFF, 0x400);
    func_00264770(object);
    return 0;
}
