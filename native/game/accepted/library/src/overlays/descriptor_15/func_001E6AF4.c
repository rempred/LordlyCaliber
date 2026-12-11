#include "game/battle_image_strip.h"
#include "game/ovl00_image_layout.h"
#include "game/descriptor_15_image_resources.h"

extern Vtx1F8 *D_80197178;
u32 func_001CE070(s32 format, u32 width);
u32 func_001CE0C4(s32 format, u32 width);

void func_001E6AF4(u8 *image, u8 mode, int offset_x, int offset_y)
{
    ImagePart *part = (ImagePart *)(image + 8);
    int part_index;
    for (part_index = 0; part_index < image[3]; part = part->next, part_index++) {
        ImagePart *current = part;
        u8 *pixels;
        int rows;
        Vtx1F8 *start;
        int remaining, width, left, right, top, row, strip_height;
        rows = 0x1000 / (int)func_001CE070(3, current->width);
        remaining = current->height;
        start = D_80197178;
        pixels = (u8 *)(current + 1);
        width = current->width;
        left = (u16)current->x + offset_x;
        right = left + width;
        top = (u16)current->y + offset_y;
        row = 0;
        while (remaining > 0) {
            write_strip_vertex(D_80197178++, left, -(top + row), 0, row);
            write_strip_vertex(D_80197178++, right, -(top + row), width, row);
            if (rows >= remaining) {
                row += remaining;
                write_strip_vertex(D_80197178++, left, -(top + row), 0, row);
                write_strip_vertex(D_80197178++, right, -(top + row), width, row);
                break;
            }
            remaining -= rows;
            row += rows;
        }
        remaining = current->height;
        row = 0;
        while (start + 2 < D_80197178) {
            strip_height = rows;
            if (remaining < rows) strip_height = remaining - 1;
            COMBAT_DRAW_PAIR(0xFD180000 | ((func_001CE0C4(3, current->width) - 1) & 0xFFF), (u32)pixels);
            COMBAT_DRAW_PAIR(0xF5180000 | LINE(func_001CE0C4(3, current->width) * 2), 0x07000000);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(func_001CE0C4(3, current->width)) | YBOUND(row + strip_height));
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5180000 | LINE(func_001CE0C4(3, current->width) * 2), 0);
            COMBAT_DRAW_PAIR(0xF2000000 | YBOUND(row), XBOUND(func_001CE0C4(3, current->width)) | YBOUND(row + strip_height));
            COMBAT_DRAW_PAIR(0x01004008, (u32)start);
            COMBAT_DRAW_PAIR(0x06000406, 0x602);
            start += 2;
            remaining -= strip_height;
            row += strip_height;
        }
    }
}
