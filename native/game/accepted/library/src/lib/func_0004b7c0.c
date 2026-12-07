#include "common/types.h"
#include "game/combat_draw_commands.h"

/* Three retail copies of 2^32 correct signed conversions of unsigned texel indices. */
extern const double D_80190C60;
extern const double D_80190C68;
extern const double D_80190C70;
#define EMIT(a, b) { \
    CombatDrawCommand *cmd = dl++; \
    cmd->first = (a); \
    cmd->second = (b); \
}
#define SYNC() EMIT(0xe7000000, 0)
#define POSITIVE(v) ((v) > 0.0f ? (v) : 0.0f)
#define LIMIT(v, m) ((v) < (m) ? (v) : (m))
#define U32_TO_FLOAT(value, correction) \
    ((float)((s32)(value) < 0 ? (double)(s32)(value) + (correction) : (double)(s32)(value)))
#define SCREEN(origin, end, extent, i) (((end) - (origin)) / U32_TO_FLOAT((extent) - 1, indexCorrection) * U32_TO_FLOAT(i, indexCorrection) + (origin))
#define TEXEL(coord, origin, end, extent) ((((coord) - (origin)) * U32_TO_FLOAT((extent) - 1, indexCorrection)) / ((end) - (origin)) + 0.125f)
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

void func_0004b7c0(CombatDrawCommand **cursor, const void *image, u32 format, u32 size,
                   u32 width, u32 height, u32 tileWidth, u32 tileHeight,
                   float left, float top, float right, float bottom)
{
    CombatDrawCommand *dl;
    u32 row, col;
    u32 colNumerator;
    double indexCorrection;
    s32 dsdx, dtdy;
    float x0, y0, x1, y1;
    float texLeft, texTop, texRight, texBottom;

    dsdx = (s32)(U32_TO_FLOAT(width - 1, D_80190C60) / (right - left) * 1024.0f + 0.5f);
    dtdy = (s32)(U32_TO_FLOAT(height - 1, D_80190C68) / (bottom - top) * 1024.0f + 0.5f);
    dl = *cursor;
    SYNC();
    for (row = 0; row < (height + tileHeight - 1) / tileHeight; row++) {
        colNumerator = width + tileWidth - 1;
        indexCorrection = D_80190C70;
        for (col = 0; col < colNumerator / tileWidth; col++) {
            x0 = POSITIVE(SCREEN(left, right, width, col * tileWidth));
            y0 = POSITIVE(SCREEN(top, bottom, height, row * tileHeight));
            x1 = LIMIT(SCREEN(left, right, width, (col + 1) * tileWidth), right);
            y1 = LIMIT(SCREEN(top, bottom, height, (row + 1) * tileHeight), bottom);
            texLeft = TEXEL(x0, left, right, width);
            texTop = TEXEL(y0, top, bottom, height);
            texRight = TEXEL(x1, left, right, width);
            texBottom = TEXEL(y1, top, bottom, height);
            /* Four-bit loads halve the image width and horizontal load coordinates. */
            if (size == 0) {
                LOAD_TILE(0x80000, 0, width >> 1, (TEX_RIGHT - TEX_LEFT + 1) >> 1, 2);
            } else {
                LOAD_TILE(0x100000, 0x100000, width, (TEX_RIGHT - TEX_LEFT + 1) * 2, 4);
            }
            SYNC();
            EMIT(PACK(0xe4000000, x1 * 4.0f, y1 * 4.0f), PACK(0, x0 * 4.0f, y0 * 4.0f));
            EMIT(0xe1000000, ((u32)(s32)(texLeft * 32.0f) << 16) | (u16)(s32)(texTop * 32.0f));
            EMIT(0xf1000000, ((u32)dsdx << 16) | (dtdy & 0xffff));
            SYNC();
        }
    }
    SYNC();
    *cursor = dl;
}
