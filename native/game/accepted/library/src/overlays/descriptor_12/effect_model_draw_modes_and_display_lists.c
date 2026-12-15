/*
 * Select the effect draw mode and emit transformed
 * model display lists. The scene node and render queue
 * callbacks share the drawing code in func_00263AF0.
 */
#include "game/dispatch_view.h"
#include "game/effect_geometry_e05_internal.h"
#include "game/resource_dispatcher_types.h"

extern CombatDrawCommand D_80220250[];
extern CombatDrawCommand D_802202D0[];

static inline void emit_draw_mode(E05DrawObject *object)
{
    switch (object->mode_10) {
    case 0: {
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80220250);
        break;
    }
    case 1: {
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_802202D0);
        break;
    }
    default:
        /* The original dispatch sends unsupported values to a self-loop. */
        for (;;) {}
    }
    if (object->flags_00 & 2) {
        COMBAT_DRAW_PAIR(0xE200001C, 0x004041C8);
    }
    if (object->flags_00 & 1) {
        COMBAT_DRAW_PAIR(0xD9FFFFFF, 0x400);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

void func_002639E0(E05DrawObject *object)
{
    emit_draw_mode(object);
}

#define E05_EMIT(a, b) COMBAT_DRAW_PAIR((a), (u32)(b))

void func_00263AF0(E05Object263AF0 *object)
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
    E05_EMIT(0xE7000000, 0);
    E05_EMIT(0xDB060038, (u32)object->segment_14 - 0x80000000);
    E05_EMIT(0xE7000000, 0);
    E05_EMIT(0xDE000000, 0x0E000000);
    E05_EMIT(0xD8380002, 0x40);
    D_801969B0++;
}

#undef E05_EMIT

s32 func_00263CE4(u8 *input)
{
    E05DrawObject *object = (E05DrawObject *)(input + 0x18);
    emit_draw_mode(object);
    func_00263AF0((E05Object263AF0 *)object);
    return 0;
}

s32 func_00263E10(u8 *input)
{
    E05DrawObject *object = (E05DrawObject *)(input + 0x14);
    emit_draw_mode(object);
    func_00263AF0((E05Object263AF0 *)object);
    return 0;
}
