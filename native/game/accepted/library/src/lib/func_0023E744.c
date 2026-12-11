#include "game/combat_draw.h"
#include "game/image_pixel_write.h"
typedef struct {
    s32 x0;
    s32 y0;
    s32 x1;
    s32 y1;
} Rect23;
void func_0023E744(Rect23 a, Rect23 b, u8 *dst, u8 *src);
u32 D_801BF59C(u8 *img, u8 *pal, u32 fmt, u32 siz, u32 w, u32 h, u32 x, u32 y);
static inline void BlitRect23(u8 *dst, s32 dx, s32 dy, u8 *src, Rect23 r) {
    u8 *sImg = src + 8;
    u8 *dImg = dst + 8;
    u8 *sPal = sImg + D_801BE978(src[3], (*(u16 *)((u8 *)(src) + (4))), (*(u16 *)((u8 *)(src) + (6))));
    u8 *dPal = dImg + D_801BE978(dst[3], (*(u16 *)((u8 *)(dst) + (4))), (*(u16 *)((u8 *)(dst) + (6))));
    s32 i, j;
    for (j = 0; j < r.y1 - r.y0; j++) {
        for (i = 0; i < r.x1 - r.x0; i++) {
            D_801BEF14(dImg, (u16 *)dPal, dst[2], dst[3], (*(u16 *)((u8 *)(dst) + (4))), (*(u16 *)((u8 *)(dst) + (6))), dx + i, dy + j,
                          D_801BF59C(sImg, sPal, src[2], src[3], (*(u16 *)((u8 *)(src) + (4))), (*(u16 *)((u8 *)(src) + (6))),
                                        r.x0 + i, r.y0 + j));
        }
    }
}
void func_0023E744(Rect23 a, Rect23 b, u8 *dst, u8 *src) {
    s32 x;
    s32 y;
    s32 w = a.x1 - a.x0;
    s32 h = a.y1 - a.y0;
    for (y = 0; y < h; y += b.y1 - b.y0) {
        Rect23 r = b;
        if (h < y + r.y1 - r.y0) {
            r.y1 = r.y0 + h - y;
        }
        for (x = 0; x < w; x += b.x1 - b.x0) {
            if (w < x + r.x1 - r.x0) {
                r.x1 = r.x0 + w - x;
            }
            BlitRect23(dst, a.x0 + x, a.y0 + y, src, r);
        }
    }
}
u32 D_801BF59C(u8 *img, u8 *pal, u32 fmt, u32 siz, u32 w, u32 h, u32 x, u32 y);
