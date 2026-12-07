#include "game/battle_image_strip.h"

typedef struct { u8 *img; } ImgRef1F8;
typedef struct { u8 field00[4]; u16 width, height; } ImageSize;
extern Vtx1F8 *D_80197178;

void func_001F91E8(ImgRef1F8 *ref)
{
    ImageSize *image = (ImageSize *)ref->img;
    u8 *pixels;
    int rows, half_y;
    Vtx1F8 *start;
    int stride, remaining, width, left, right, strip_height, row;
    stride = func_00201E38(2, image->width);
    remaining = image->height;
    width = image->width;
    pixels = (u8 *)(image + 1);
    rows = 0x1000 / stride;
    left = -(width / 2);
    right = width / 2;
    half_y = remaining / 2;
    start = D_80197178;
    row = 0;
    while (remaining > 0) {
        write_strip_vertex(D_80197178++, left, half_y - row, 0, row);
        write_strip_vertex(D_80197178++, right, half_y - row, width, row);
        if (rows >= remaining) {
            row += remaining;
            write_strip_vertex(D_80197178++, left, half_y - row, 0, row);
            write_strip_vertex(D_80197178++, right, half_y - row, width, row);
            break;
        }
        remaining -= rows;
        row += rows;
    }
    remaining = image->height;
    row = 0;
    while (start + 2 < D_80197178) {
        strip_height = rows;
        if (remaining < rows) strip_height = remaining;
        COMBAT_DRAW_PAIR(0xFD100000 | ((func_00201E9C(2, width) - 1) & 0xFFF), (u32)pixels);
        COMBAT_DRAW_PAIR(0xF5100000 | LINE(func_00201E9C(2, width) * 2), 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(func_00201E9C(2, width)) | YBOUND(row + strip_height - 1));
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5100000 | LINE(func_00201E9C(2, width) * 2), 0);
        COMBAT_DRAW_PAIR(0xF2000000 | YBOUND(row), XBOUND(func_00201E9C(2, width)) | YBOUND(row + strip_height - 1));
        COMBAT_DRAW_PAIR(0x01004008, (u32)start);
        COMBAT_DRAW_PAIR(0x06000406, 0x602);
        start += 2;
        remaining -= strip_height;
        row += strip_height;
    }
}
