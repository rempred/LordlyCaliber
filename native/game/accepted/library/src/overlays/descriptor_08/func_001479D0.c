#include "game/ovl08_marker.h"

static __inline__ s32 unit_index(DisplayUnit *unit)
{
    s32 i;
    s32 count = g_map_unit_active_count;
    DisplayUnit **units = g_map_unit_ptrs;
    for (i = 0; i < (s32)count; i++) {
        if (units[i] == unit)
            return i;
    }
    for (;;) {
    }
}

void func_001479D0(DisplayUnit *unit)
{
    Ovl08Marker *marker = resource_alloc(0xDC);
    s32 slot, i, palette, direction;
    s32 mode;
    memset_00023780(marker, 0xDC);
    for (slot = 0; slot < D_801FDA32; slot++) {
        if (!D_801FDA34[slot])
            break;
    }
    mode = 0;
    palette = !(unit->flags & 8);
    direction = func_00145EB0(*(float *)((u8 *)unit + 0x18));
    if (unit->field_70 == 1) {
        u32 bits = unit->flags & 0x40;
        mode = bits == 0;
    }
    func_00146730(&marker->animation, marker->transform, palette, func_001460B8(unit, mode), direction,
                  mode);
    if (unit->flags & 0x20000) {
        marker->state = 1;
        marker->step = 3;
    }
    marker->red = marker->green = marker->blue = marker->alpha = 255;
    marker->alpha = 0;
    marker->unit = unit;
    marker->priority = g_map_unit_active_count - unit_index(unit);
    func_00145DC8(marker->callback, (s32)func_0014C59C);
    func_00145DD0(marker->callback, (s32)marker->transform);
    D_801FDA34[slot] = marker;
}
