#include "game/battle_image_strip.h"
#include "game/ovl00_image_layout.h"
#include "game/descriptor_15_image_resources.h"

u32 func_001CE070(int format, u32 width);
u32 func_001CE0C4(int format, u32 width);

extern Vtx1F8 *D_80197178;

void func_001E7884(u8 *image)
{
    ImagePart *part = (ImagePart *)(image + 8);
    int part_index;
    for (part_index = 0; part_index < image[3]; part = part->next, part_index++) {
        ImagePart *current = part;
        u8 *pixels;
        int stride, rows, alpha_stride;
        Vtx1F8 *start;
        int remaining, row, strip_height;
        int left, width, right;
        stride = func_001CE070(2, current->width);
        alpha_stride = func_001CE070(1, current->width);
        remaining = current->height;
        start = D_80197178;
        pixels = (u8 *)(current + 1);
        rows = 0x1000 / (stride + alpha_stride);
        width = current->width;
        left = current->x;
        right = (s16)(current->x + current->width);
        row = 0;
        while (remaining > 0) {
            write_strip_vertex(D_80197178++, left, -((u16)current->y + row), 0, row);
            write_strip_vertex(D_80197178++, right, -((u16)current->y + row), width, row);
            if (rows >= remaining) {
                row += remaining;
                write_strip_vertex(D_80197178++, left, -((u16)current->y + row), 0, row);
                write_strip_vertex(D_80197178++, right, -((u16)current->y + row), width, row);
                break;
            }
            remaining -= rows;
            row += rows;
        }
        remaining = current->height;
        row = 0;
        while (start + 2 < D_80197178) {
            strip_height = rows;
            if (remaining < rows) strip_height = remaining;
            COMBAT_DRAW_PAIR(0xFD100000 | ((func_001CE0C4(2, current->width) - 1) & 0xFFF), (u32)pixels);
            COMBAT_DRAW_PAIR(0xF5100000 | LINE(current->width * 2), 0x07000000);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(current->width) | YBOUND(row + strip_height - 1));
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5100000 | LINE(current->width * 2), 0);
            COMBAT_DRAW_PAIR(0xF2000000 | YBOUND(row), XBOUND(current->width) | YBOUND(row + strip_height - 1));
            COMBAT_DRAW_PAIR(0xFD880000 | ((func_001CE0C4(1, current->width) - 1) & 0xFFF), (u32)(pixels + stride * current->height));
            COMBAT_DRAW_PAIR(0xF5880000 | LINE(current->width) | ((rows * stride / 8) & 0x1FF), 0x07000000);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(current->width) | YBOUND(row + strip_height - 1));
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5880000 | LINE(current->width) | ((rows * stride / 8) & 0x1FF), 0x01000000);
            COMBAT_DRAW_PAIR(0xF2000000 | YBOUND(row), 0x01000000 | XBOUND(current->width) | YBOUND(row + strip_height - 1));
            COMBAT_DRAW_PAIR(0x01004008, (u32)start);
            COMBAT_DRAW_PAIR(0x06000406, 0x602);
            start += 2;
            row += strip_height;
            remaining -= strip_height;
        }
    }
}
