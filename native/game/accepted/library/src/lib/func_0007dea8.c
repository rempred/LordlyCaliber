#include "game/cold_boot_loader_79730.h"

#define BLEND_FOUR(dx, dy, sourceX, sourceY) { \
    s32 row = (dy) * 320; \
    s32 col = (dx); \
    s32 srcCol = (sourceX); \
    s32 srcRow = (sourceY) * 320; \
    func_0007dce8(center + col + row, center + srcCol + srcRow); \
    func_0007dce8(center + col - row, center + srcCol - srcRow); \
    func_0007dce8(center - col + row, center - srcCol + srcRow); \
    func_0007dce8(center - col - row, center - srcCol - srcRow); \
}

void func_0007dea8(s16 cx, s16 cy)
{
    u16 *center;
    s16 sx, sy, x, y, error;
    s32 radius, limit;
    s16 scale = D_80197AF8->radiusScale;
    center = (u16 *)D_80197AF8->buffer3C + cx + cy * 320;
    for (radius = scale * 2 + 1, limit = scale * 8 + 3; radius < limit; radius++) {
        x = radius;
        y = 0;
        error = x;
        while (x >= y) {
            s32 wideX = (s16)x;
            s16 wideY = y;
            sx = x + 1;
            if (wideY == 0 || wideY * 2 < wideX) sy = y;
            else sy = y + 1;
            if ((sx < 160) & (sy < 120)) {
                BLEND_FOUR(x, y, sx, sy);
            }
            if ((sy < 160) & (sx < 120)) {
                BLEND_FOUR(y, x, sy, sx);
            }
            error = (error + 1) - ((u32)y++ << 1);
            if (error < 0) {
                error += ((u32)(x-- - 1) << 1);
            }
        }
    }
}
