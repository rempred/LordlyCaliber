#include "game/loader_2447a0_entries.h"
#include "game/loader_2447a0_texture.h"

void func_00246270(u8 *image, s32 s, s32 t, s32 width, s32 height, float x, float y)
{
    s32 bytesPerRow = func_00201E38(image[3], width);
    s32 rows = 4096 / bytesPerRow;
    s32 left, top, row;
    if (image[2] == 2) {
        rows = 2048 / bytesPerRow;
    }
    left = x * 4.0f;
    top = y * 4.0f;
    for (row = 0; row < height; row += rows - 1) {
        s32 count = rows;
        s32 stride, tileTop;
        if (height - row < rows) {
            count = height - row;
        }
        stride = TILE_WIDTH(image);
        tileTop = t + row;
        func_001FD56C(image + 8, 0, 0, image[2], image[3], stride, IMG_HEIGHT(image), s, tileTop,
                      s + func_00201E9C(image[3], width) - 1, tileTop + count - 1, 0, 0, 0, 0, 0, 0, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        DRAW_STRIP(left, top + row * 4, left + width * 4, top + (row + count) * 4, s, tileTop);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}
