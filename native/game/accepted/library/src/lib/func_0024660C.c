#include "game/loader_2447a0_entries.h"
#include "game/loader_2447a0_texture.h"

#define TEX_LINE(bytes) ((((bytes) + 7) >> 3) & 0x1FF)
#define BOUNDS(x, y, scale) ((((u32)(x) * (scale) & 0xFFF) << 12) | ((u32)(y) * 4 & 0xFFF))
#define TILE_END(image, y, scale, tile) ((((TILE_WIDTH(image) - 1) * (scale) & 0xFFF) << 12) | ((u32)(tile) << 24) | ((u32)(y) * 4 & 0xFFF))
#define LOAD_ROWS(image, units, bytes, loadScale, imageCmd, loadCmd, renderCmd, memory, tile) { \
    COMBAT_DRAW_PAIR((imageCmd) | (((units) - 1) & 0xFFF), (u32)((image) + 8)); \
    COMBAT_DRAW_PAIR((loadCmd) | (TEX_LINE(bytes) << 9) | ((memory) & 0x1FF), 0x07000000); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF4000000 | BOUNDS(0, row, loadScale), \
                     TILE_END(image, row + count - 1, loadScale, 7)); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR((renderCmd) | (TEX_LINE(bytes) << 9) | ((memory) & 0x1FF), (tile) << 24); \
    COMBAT_DRAW_PAIR(0xF2000000 | BOUNDS(0, row, 4), \
                     TILE_END(image, row + count - 1, 4, tile)); \
}

void func_0024660C(u8 *image, u8 *palette, s32 s, s32 t, s32 width, s32 height, float x, float y)
{
    s32 bytesPerRow = func_00201E38(image[3], width);
    s32 rows = 4096 / (s32)(bytesPerRow + func_00201E38(image[3], width));
    s32 left = x * 4.0f, top = y * 4.0f;
    s32 row;
    for (row = 0; row < height; row += rows) {
        s32 count = rows;
        if (height - row < rows) count = height - row;
        if (palette[3] == 0) {
            LOAD_ROWS(palette, TILE_WIDTH(palette) >> 1, TILE_WIDTH(palette) >> 1, 2,
                      0xFD880000, 0xF5880000, 0xF5800000, rows * bytesPerRow / 8, 0);
        } else {
            LOAD_ROWS(palette, TILE_WIDTH(palette), TILE_WIDTH(palette), 4,
                      0xFD880000, 0xF5880000, 0xF5880000, rows * bytesPerRow / 8, 0);
        }
        LOAD_ROWS(image, TILE_WIDTH(image), TILE_WIDTH(image) * 2, 4,
                  0xFD100000, 0xF5100000, 0xF5100000, 0, 1);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        DRAW_STRIP(left, top + row * 4, left + width * 4, top + (row + count) * 4, s, t + row);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}
