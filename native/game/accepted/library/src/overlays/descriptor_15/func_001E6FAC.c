#include "game/battle_image_strip.h"
#include "game/ovl00_image_layout.h"
#include "game/descriptor_15_image_resources.h"

extern Vtx1F8 *D_80197178;
u32 func_001CE070(s32 format, u32 width);
u32 func_001CE0C4(s32 format, u32 width);

void func_001E6FAC(u8 *image, u8 mode, int offset_x, int offset_y)
{
    ImagePart *part = (ImagePart *)(image + 8);
    int part_index;
    for (part_index = 0; part_index < image[3]; part = part->next, part_index++) {
        ImagePart *current = part;
        u8 *pixels;
        int stride, alpha_stride, rows, top;
        Vtx1F8 *start;
        int remaining;
        int width, left, right, row;
        stride = func_001CE070(2, current->width);
        alpha_stride = func_001CE070(1, current->width);
        remaining = current->height;
        start = D_80197178;
        pixels = (u8 *)(current + 1);
        rows = 0x1000 / (stride + alpha_stride);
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
            write_strip_vertex(D_80197178++, left, -(top + row + rows), 0, row + rows);
            write_strip_vertex(D_80197178++, right, -(top + row + rows), width, row + rows);
            row += rows - 1;
            remaining -= rows - 1;
        }
        remaining = current->height;
        row = 0;
        while (start < D_80197178) {
            int strip_height = rows;
            if (remaining < rows) strip_height = remaining - 1;
            if (mode == 0) {
                COMBAT_DRAW_PAIR(0xFD100000 | ((func_001CE0C4(2, current->width) - 1) & 0xFFF), (u32)pixels);
                COMBAT_DRAW_PAIR(0xF5100000 | LINE(func_001CE0C4(2, current->width) * 2), 0x07000000);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(func_001CE0C4(2, current->width)) | YBOUND(row + strip_height));
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xF5100000 | LINE(func_001CE0C4(2, current->width) * 2), 0);
                COMBAT_DRAW_PAIR(0xF2000000 | YBOUND(row), XBOUND(func_001CE0C4(2, current->width)) | YBOUND(row + strip_height));
            } else {
                COMBAT_DRAW_PAIR(0xFD880000 | ((func_001CE0C4(1, current->width) - 1) & 0xFFF), (u32)(pixels + stride * current->height));
                COMBAT_DRAW_PAIR(0xF5880000 | LINE(func_001CE0C4(1, current->width)), 0x07000000);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(func_001CE0C4(1, current->width)) | YBOUND(row + strip_height - 1));
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xF5880000 | LINE(func_001CE0C4(1, current->width)), 0);
                COMBAT_DRAW_PAIR(0xF2000000 | YBOUND(row), XBOUND(func_001CE0C4(1, current->width)) | YBOUND(row + strip_height - 1));
                COMBAT_DRAW_PAIR(0xFD100000 | ((func_001CE0C4(2, current->width) - 1) & 0xFFF), (u32)pixels);
                COMBAT_DRAW_PAIR((LINE(func_001CE0C4(2, current->width) * 2) | 0xF5100000) | ((rows * alpha_stride / 8) & 0x1FF), 0x07000000);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(func_001CE0C4(2, current->width)) | YBOUND(row + strip_height - 1));
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR((LINE(func_001CE0C4(2, current->width) * 2) | 0xF5100000) | ((rows * alpha_stride / 8) & 0x1FF), 0x01000000);
                COMBAT_DRAW_PAIR(0xF2000000 | YBOUND(row), 0x01000000 | XBOUND(func_001CE0C4(2, current->width)) | YBOUND(row + strip_height - 1));
            }
            COMBAT_DRAW_PAIR(0x01004008, (u32)start);
            COMBAT_DRAW_PAIR(0x06000406, 0x602);
            start += 4;
            row += strip_height - 1;
            remaining -= strip_height - 1;
        }
    }
}
