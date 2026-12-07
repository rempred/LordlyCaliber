#include "common/types.h"

typedef struct {
    u16 field00;
    u16 x, y;
    volatile u16 start_left, start_top, start_right, start_bottom;
    s16 end_left, end_top, end_right, end_bottom;
    u8 duration;
    u8 state, ticks, frame;
    u8 elapsed;
    u8 pad1B;
    s16 alpha, left, top, right, bottom;
} RectTransition;

static __inline__ s32 edge_step(u16 start, s16 end, u8 tick, u8 duration) {
    return (end - (s16)start) * tick / duration;
}

void func_001BD89C(RectTransition *rect) {
    switch (rect->state) {
    case 0: {
        s32 alpha;
        u8 next_tick;
        {
            u16 start = rect->start_left;
            s32 step = edge_step(start, rect->end_left, rect->elapsed, rect->duration);
            rect->left = rect->x + start + step;
        }
        {
            u16 start = rect->start_top;
            s32 step = edge_step(start, rect->end_top, rect->elapsed, rect->duration);
            rect->top = rect->y + start + step;
        }
        {
            u16 start = rect->start_right;
            s32 step = edge_step(start, rect->end_right, rect->elapsed, rect->duration);
            rect->right = rect->x + start + step;
        }
        alpha = rect->elapsed * 255 / rect->duration;
        rect->alpha = alpha;
        {
            u16 start = rect->start_bottom;
            s32 step = edge_step(start, rect->end_bottom, rect->elapsed, rect->duration);
            rect->bottom = rect->y + start + step;
        }
        next_tick = ++rect->elapsed;
        if (next_tick > rect->duration) {
            rect->elapsed = 0;
            rect->state = 1;
        }
        break;
    }
    case 1:
        if (++rect->elapsed >= 5) {
            rect->elapsed = 0;
            rect->state = 2;
        }
        break;
    case 2: {
        s32 fade = 16;
        s32 alpha = 255 + rect->elapsed * -255 / fade;
        u8 next_tick;
        rect->alpha = alpha;
        next_tick = ++rect->elapsed;
        if (fade < next_tick) rect->state = 3;
        break;
    }
    case 3:
        rect->elapsed = 0;
        rect->state = 0;
        break;
    }
    if (++rect->ticks & 1) {
        rect->frame = (rect->frame + 1) & 3;
    }
}
