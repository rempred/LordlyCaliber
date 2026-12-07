#include "overlays/descriptor_18_clip_rect.h"

extern u8 D_8022A1E0[4];
extern void *__builtin_memcpy(void *, const void *, unsigned int);

static __inline__ void copy_rect(Rect1BB *to, Rect1BB *from) {
    to->y0 = from->y0;
    to->y1 = from->y1;
    to->x0 = from->x0;
    to->x1 = from->x1;
}

static __inline__ s32 sort_same_source(s16 *coords) {
    s32 first, next;
    u8 order[4];
    __builtin_memcpy(order, D_8022A1E0, 4);
    for (first = 0; first < 3; first++) {
        for (next = first + 1; next < 4; next++) {
            s16 lower = coords[first];
            s16 other = coords[next];
            if (lower > other) {
                u8 tag;
                coords[next] = lower;
                coords[first] = other;
                tag = order[next];
                order[next] = order[first];
                order[first] = tag;
            }
        }
    }

    {
        s32 first_tag = order[0];
        s32 next_tag = order[1];
        return next_tag == first_tag;
    }
}

void func_001C23EC(s16 *edges) {
    s16 y[4], x[4];
    Rect1BB intersection, pieces[4];
    s32 slot, count, piece;
    for (slot = 0; slot < D_8022A720.count; slot++) {
        Rect1BB *rect = &D_8022A720.rects[slot];
        y[0] = D_8022A720.rects[slot].y0;
        y[1] = D_8022A720.rects[slot].y1;
        y[2] = edges[1];
        y[3] = edges[3];
        if (sort_same_source(y)) continue;
        x[0] = D_8022A720.rects[slot].x0;
        x[1] = D_8022A720.rects[slot].x1;
        x[2] = edges[0];
        x[3] = edges[2];
        if (sort_same_source(x)) continue;
        intersection.y0 = y[1];
        intersection.y1 = y[2];
        intersection.x0 = x[1];
        intersection.x1 = x[2];
        count = func_001C22F0(rect, &intersection, pieces);
        if (count > 0) {
            copy_rect(rect, pieces);
            for (piece = 1; piece < count; piece++) {
                if ((u32)D_8022A720.count >= 30) {
                    for (;;) {}
                }

                {
                    Rect1BB *out = &D_8022A720.rects[D_8022A720.count++];
                    out->y0 = pieces[piece].y0;
                    out->y1 = pieces[piece].y1;
                    out->x0 = pieces[piece].x0;
                    out->x1 = pieces[piece].x1;
                }
            }
        }
    }
}
