#include "game/battle_image_strip.h"
#include "game/battle_image_parts.h"

typedef struct ImagePart {
    u16 x, y, width, height;
    u8 field08[4];
    struct ImagePart *next;
} ImagePart;

#define EMIT(a, b) { CombatDrawCommand *cmd = gfx++; cmd->first = (a); cmd->second = (b); }

void func_001F962C(void *vertices, void *commands, u8 *image, u8 mode, int offset_x, int offset_y)
{
    Vtx1F8 *vtx = *(Vtx1F8 **)vertices;
    CombatDrawCommand *gfx = *(CombatDrawCommand **)commands;
    ImagePart *part = (ImagePart *)(image + 8);
    int i;
    for (i = 0; i < image[3]; part = part->next, i++) {
        ImagePart *current = part;
        u8 *pixels;
        int stride, alpha_stride, rows, top;
        Vtx1F8 *start;
        int remaining;
        int width, left, right, row;
        stride = func_00201E38(2, current->width);
        alpha_stride = func_00201E38(1, current->width);
        start = vtx;
        remaining = current->height;
        pixels = (u8 *)(current + 1);
        rows = 0x1000 / (stride + alpha_stride);
        width = current->width;
        left = current->x + offset_x;
        right = left + width;
        top = current->y + offset_y;
        row = 0;
        while (remaining > 0) {
            write_strip_vertex(vtx++, left, -(top + row), 0, row);
            write_strip_vertex(vtx++, right, -(top + row), width, row);
            if (rows >= remaining) {
                row += remaining;
                write_strip_vertex(vtx++, left, -(top + row), 0, row);
                write_strip_vertex(vtx++, right, -(top + row), width, row);
                break;
            }
            write_strip_vertex(vtx++, left, -(top + row + rows), 0, row + rows);
            write_strip_vertex(vtx++, right, -(top + row + rows), width, row + rows);
            row += rows - 1;
            remaining -= rows - 1;
        }
        remaining = current->height;
        row = 0;
        while (start < vtx) {
            int strip_height = rows;
            if (remaining < rows) strip_height = remaining - 1;
            if (mode == 0) {
                EMIT(0xFD100000 | ((func_00201E9C(2, current->width) - 1) & 0xFFF), (u32)pixels);
                EMIT(0xF5100000 | LINE(func_00201E9C(2, current->width) * 2), 0x07000000);
                EMIT(0xE6000000, 0);
                EMIT(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(func_00201E9C(2, current->width)) | YBOUND(row + strip_height));
                EMIT(0xE7000000, 0);
                EMIT(0xF5100000 | LINE(func_00201E9C(2, current->width) * 2), 0);
                EMIT(0xF2000000 | YBOUND(row), XBOUND(func_00201E9C(2, current->width)) | YBOUND(row + strip_height));
            } else {
                EMIT(0xFD880000 | ((func_00201E9C(1, current->width) - 1) & 0xFFF), (u32)(pixels + stride * current->height));
                EMIT(0xF5880000 | LINE(func_00201E9C(1, current->width)), 0x07000000);
                EMIT(0xE6000000, 0);
                EMIT(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(func_00201E9C(1, current->width)) | YBOUND(row + strip_height - 1));
                EMIT(0xE7000000, 0);
                EMIT(0xF5880000 | LINE(func_00201E9C(1, current->width)), 0);
                EMIT(0xF2000000 | YBOUND(row), XBOUND(func_00201E9C(1, current->width)) | YBOUND(row + strip_height - 1));
                EMIT(0xFD100000 | ((func_00201E9C(2, current->width) - 1) & 0xFFF), (u32)pixels);
                EMIT((LINE(func_00201E9C(2, current->width) * 2) | 0xF5100000) | ((rows * alpha_stride / 8) & 0x1FF), 0x07000000);
                EMIT(0xE6000000, 0);
                EMIT(0xF4000000 | YBOUND(row), 0x07000000 | XBOUND(func_00201E9C(2, current->width)) | YBOUND(row + strip_height - 1));
                EMIT(0xE7000000, 0);
                EMIT((LINE(func_00201E9C(2, current->width) * 2) | 0xF5100000) | ((rows * alpha_stride / 8) & 0x1FF), 0x01000000);
                EMIT(0xF2000000 | YBOUND(row), 0x01000000 | XBOUND(func_00201E9C(2, current->width)) | YBOUND(row + strip_height - 1));
            }
            EMIT(0x01004008, (u32)start);
            EMIT(0x06000406, 0x602);
            start += 4;
            row += strip_height - 1;
            remaining -= strip_height - 1;
        }
    }
    *(Vtx1F8 **)vertices = vtx;
    *(CombatDrawCommand **)commands = gfx;
}
