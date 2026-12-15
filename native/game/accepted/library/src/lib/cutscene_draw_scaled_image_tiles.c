/*
 * Map a source image onto a destination rectangle one tile at a time.
 * Compute texture steps and clip tile coordinates for the mission backdrop.
 */
#include "common/types.h"
#include "game/combat_draw_commands.h"

#define EMIT COMBAT_DRAW_PAIR
#define SYNC() EMIT(0xe7000000, 0)
#define POSITIVE(v) ((v) > 0.0f ? (v) : 0.0f)
#define LIMIT(v, m) ((v) < (m) ? (v) : (m))
#define SCREEN(origin, end, extent, i) (((end) - (origin)) / ((float)((extent) - 1)) * ((float)(i)) + (origin))
#define TEXEL(coord, origin, end, extent) ((((coord) - (origin)) * ((float)((extent) - 1))) / ((end) - (origin)) + 0.125f)
#define PACK(op, x, y) ((op) | (((u32)(x) & 0xfff) << 12) | ((u32)(y) & 0xfff))
#define TEX_LEFT ((u32)texLeft)
#define TEX_TOP ((u32)texTop)
#define TEX_RIGHT LIMIT((u32)(texRight + 0.9999f), width - 1)
#define TEX_BOTTOM LIMIT((u32)(texBottom + 0.9999f), height - 1)
#define TILE_LINE(bytes) (((((bytes) + 7) >> 3) & 0x1ff) << 9)
#define FORMAT_WORD ((format & 7) << 21)
#define LOAD_TILE(imgSize, tileSize, imgWidth, rowBytes, xScale) { \
    EMIT(0xfd000000 | FORMAT_WORD | (imgSize) | (((imgWidth) - 1) & 0xfff), (u32)image); \
    EMIT(0xf5000000 | FORMAT_WORD | (imgSize) | TILE_LINE(rowBytes), 0x07080200); \
    EMIT(0xe6000000, 0); \
    EMIT(PACK(0xf4000000, TEX_LEFT * (xScale), TEX_TOP * 4), \
         PACK(0x07000000, TEX_RIGHT * (xScale), TEX_BOTTOM * 4)); \
    SYNC(); \
    EMIT(0xf5000000 | FORMAT_WORD | (tileSize) | TILE_LINE(rowBytes), 0x00080200); \
    EMIT(PACK(0xf2000000, TEX_LEFT * 4, TEX_TOP * 4), \
         PACK(0, TEX_RIGHT * 4, TEX_BOTTOM * 4)); \
}

void func_00287FB8(const u32 *image, s32 format, s32 size,
                   u32 width, u32 height, u32 tileWidth, u32 tileHeight,
                   float left, float top, float right, float bottom)
{
    u32 row, col;
    u32 colNumerator;
    
    s32 dsdx, dtdy;
    float x0, y0, x1, y1;
    float texLeft, texTop, texRight, texBottom;

    dsdx = (s32)(((float)(width - 1)) / (right - left) * 1024.0f + 0.5f);
    dtdy = (s32)(((float)(height - 1)) / (bottom - top) * 1024.0f + 0.5f);
    for (row = 0; row < (height + tileHeight - 1) / tileHeight; row++) {
        colNumerator = width + tileWidth - 1;
        for (col = 0; col < colNumerator / tileWidth; col++) {
            x0 = POSITIVE(SCREEN(left, right, width, col * tileWidth));
            y0 = POSITIVE(SCREEN(top, bottom, height, row * tileHeight));
            x1 = LIMIT(SCREEN(left, right, width, (col + 1) * tileWidth), right);
            y1 = LIMIT(SCREEN(top, bottom, height, (row + 1) * tileHeight), bottom);
            texLeft = TEXEL(x0, left, right, width);
            texTop = TEXEL(y0, top, bottom, height);
            texRight = TEXEL(x1, left, right, width);
            texBottom = TEXEL(y1, top, bottom, height);
            switch ((u32)size) {
            case 1:
                LOAD_TILE(0x80000, 0x80000, width, TEX_RIGHT - TEX_LEFT + 1, 4);
                break;
            case 2:
                LOAD_TILE(0x100000, 0x100000, width, (TEX_RIGHT - TEX_LEFT + 1) * 2, 4);
                break;
            case 3:
                LOAD_TILE(0x180000, 0x180000, width, (TEX_RIGHT - TEX_LEFT + 1) * 2, 4);
                break;
            }
            SYNC();
            EMIT(PACK(0xe4000000, x1 * 4.0f, y1 * 4.0f), PACK(0, x0 * 4.0f, y0 * 4.0f));
            EMIT(0xe1000000, ((u32)(s32)(texLeft * 32.0f) << 16) | (u16)(s32)(texTop * 32.0f));
            EMIT(0xf1000000, ((u32)dsdx << 16) | (dtdy & 0xffff));
            SYNC();
            SYNC();
        }
    }
}
