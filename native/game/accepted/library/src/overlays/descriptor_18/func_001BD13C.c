#include "overlays/descriptor_18_layered_image.h"

extern u8 D_80229F9C[];

static __inline__ void move_axis(s32 delta, s32 end, s32 start, LayeredImage *record, s16 *out) {
    if ((u32)(delta + 1) >= 3) {
        *out = start + delta * record->elapsed / record->duration;
    } else {
        *out = end;
    }
}

#define READ_AXIS_SPAN(delta, target, origin, start, end) do { \
    (delta) = *(end) - *(start); \
    { s32 bits = (u16)*(end); (target) = (s16)bits; } \
    { s32 bits = (u16)*(start); (origin) = (s16)bits; } \
} while (0)

static __inline__ void interpolate_axis(s16 *out, const s16 *start, const s16 *end,
                                        LayeredImage *record) {
    s32 delta;
    s16 origin, target;
    READ_AXIS_SPAN(delta, target, origin, start, end);
    move_axis(delta, target, origin, record, out);
}

void func_001BD13C(LayeredImage *record) {
    u8 delay = D_80229F9C[record->phase];
    u32 index;
    if (++record->ticks <= delay) {
        record->frame = 0;
    } else if (record->ticks >= delay + 17) {
        record->ticks = 0;
        record->frame = 0;
        if (++record->phase >= 3) record->phase = 0;
    } else {
        record->frame = record->ticks - delay;
    }
    for (index = 0; index < 16; index++) {
        if (record->slots[index].mask) {
            if (record->slots[index].ticks < 8) record->slots[index].frame = 0;
            else if (record->slots[index].ticks < 12) record->slots[index].frame = 2;
            else if (record->slots[index].ticks < 14) record->slots[index].frame = 1;
            if (++record->slots[index].ticks >= 16) {
                if (record->slots[index].repeat) record->slots[index].ticks = 0;
                else record->slots[index].mask = 0;
            }
        }
    }
    if (record->elapsed < record->duration) {
        interpolate_axis(&record->x, &record->start_x, &record->target_x, record);
        interpolate_axis(&record->y, &record->start_y, &record->target_y, record);
        record->elapsed++;
        record->start_x = record->x;
        record->start_y = record->y;
    } else {
        record->x = record->target_x;
        record->y = record->target_y;
    }
}
