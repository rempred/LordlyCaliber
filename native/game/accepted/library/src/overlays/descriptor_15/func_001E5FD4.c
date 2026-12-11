#include "game/battle_image_strip.h"
#include "game/descriptor_15_image_resources.h"

extern Vtx1F8 *D_80197178;
u32 func_001CE070(s32 format, u32 width);
u32 func_001CE0C4(s32 format, u32 width);

void func_001E5FD4(SizeCE *source, s16 x, s16 y, s16 format)
{
    SizeCE *image = source;
    u8 *pixels;
    int row, strip_height;
    int rows;
    s32 top;
    s32 left;
    s32 right;
    int width;
    Vtx1F8 *start;
    int remaining;

    rows = 0x1000 / (int)func_001CE070(format, image->w);
    remaining = image->h;
    start = D_80197178;
    pixels = (u8 *)(image + 1);
    width = image->w;
    left = x;
    right = width + left;
    top = -y;
    row = 0;
    while (remaining > 0) {
        write_strip_vertex(D_80197178++, left, top - row, 0, row);
        write_strip_vertex(D_80197178++, right, top - row, width, row);
        if (rows >= remaining) {
            row += remaining;
            write_strip_vertex(D_80197178++, left, top - row, 0, row);
            write_strip_vertex(D_80197178++, right, top - row, width, row);
            break;
        }
        remaining -= rows;
        row += rows;
    }
    remaining = image->h;
    row = 0;
    while (start + 2 < D_80197178) {
        strip_height = rows;
        if (remaining < rows) strip_height = remaining;
        if (format == 3) {
            COMBAT_DRAW_PAIR(0xFD180000 | ((func_001CE0C4(3, width) - 1) & 0xFFF), (u32)pixels);
            COMBAT_DRAW_PAIR(0xF5180000 | LINE(func_001CE0C4(3, width) * 2), 0x07000000);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(func_001CE0C4(3, width)) | YBOUND(row + strip_height - 1));
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5180000 | LINE(func_001CE0C4(3, width) * 2), 0);
            COMBAT_DRAW_PAIR(0xF2000000 | YBOUND(row), XBOUND(func_001CE0C4(3, width)) | YBOUND(row + strip_height - 1));
        } else {
            COMBAT_DRAW_PAIR(0xFD100000 | ((func_001CE0C4(2, width) - 1) & 0xFFF), (u32)pixels);
            COMBAT_DRAW_PAIR(0xF5100000 | LINE(func_001CE0C4(2, width) * 2), 0x07000000);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(func_001CE0C4(2, width)) | YBOUND(row + strip_height - 1));
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5100000 | LINE(func_001CE0C4(2, width) * 2), 0);
            COMBAT_DRAW_PAIR(0xF2000000 | YBOUND(row), XBOUND(func_001CE0C4(2, width)) | YBOUND(row + strip_height - 1));
        }
        COMBAT_DRAW_PAIR(0x01004008, (u32)start);
        COMBAT_DRAW_PAIR(0x06000406, 0x602);
        start += 2;
        row += strip_height;
        remaining -= strip_height;
    }
}
