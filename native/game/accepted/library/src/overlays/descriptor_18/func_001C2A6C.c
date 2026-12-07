#include "overlays/descriptor_18_panels.h"
#include "overlays/descriptor_18_clip_rect.h"

extern u8 D_8022A821, D_8022A820, D_8022A824, D_8022A834;
extern s16 D_8022A718, D_8022A71A, D_8022A71C;
extern s16 D_8022A826, D_8022A832;
extern void bzero(void *, s32);

#define SET_RECT_ORIGIN(rect, x, y) do { \
    (rect).y0 = (y); \
    (rect).x0 = (x); \
} while (0)

static __inline__ void reset_rectangles(void) {
    s16 width;
    bzero(&D_8022A720, sizeof(D_8022A720));
    width = 320;
    D_8022A720.count = 1;
    D_8022A720.rects[0].y1 = 240;
    SET_RECT_ORIGIN(D_8022A720.rects[0], 0, 0);
    D_8022A720.rects[0].x1 = width;
}

static __inline__ void set_bounds(s16 left, s16 top, s16 right, s16 bottom) {
    D_8022A71C = right;
    D_8022A71A = top;
    D_8022A718 = left;
    D_8022A71E = bottom;
}

void func_001C2A6C(void) {
    D_8022A821 = 0;
    reset_rectangles();
    D_8022A826 = 0;
    set_bounds(0, 0, 0, 0);
    *(u16 *)&D_8022A71E = 160;
    D_8022A824 = 4;
    func_00051f74(0x5500, 0x13, func_001C27C0, 0, 0, 0, 0);
}

static void func_001C2B30(void) {
    if (!D_8022A820) return;
    if (D_8022A820 == 1) {
        D_8022A832 += 255 / D_8022A834;
        if (D_8022A832 > 255) D_8022A832 = 255;
    } else if (D_8022A820 == 2) {
        D_8022A832 -= 255 / D_8022A834;
        if (D_8022A832 < 0) {
            D_8022A832 = 0;
            D_8022A820 = 0;
        }
    }
}
