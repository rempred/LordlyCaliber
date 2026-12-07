#include "game/ovl06_ribbon.h"

extern u8 D_801B49D0[];
void guScale(void *matrix, float x, float y, float z);

#define EMIT(first, second) {       \
    RibbonGfx *command = cursor++;  \
    command->w0 = (first);          \
    command->w1 = (u32)(second);    \
}

void func_000ffdfc(Ribbon *ribbon, RibbonGfx **list, RibbonMatrix **matrices, s32 buffer)
{
    RibbonGfx *cursor = *list;
    RibbonMatrix *matrix = *matrices;
    {
        RibbonVertex *vertex = ribbon->vertices[buffer];
        RibbonVertex *base = ribbon->base;
        RibbonVertex *end = vertex + ribbon->visible;
        u8 channel;

        if (ribbon->shade) {
            for (;;) {
                if (vertex < end) {
                    for (channel = 0; channel < 4; channel++)
                        vertex->color[channel] = base->color[channel];
                    vertex += 2;
                    base += 2;
                } else {
                    break;
                }
            }
        }
    }
    func_000ff894(ribbon, buffer);
    {
        RibbonVertex *vertex, *end;
        s32 count, index;
        count = ribbon->visible;
        vertex = ribbon->vertices[buffer];
        end = vertex + count;
        index = 0;
        if (ribbon->shade) {
            for (;;) {
                s32 alpha;
                if (vertex >= end) break;
                alpha = vertex->color[3];
                alpha *= index;
                alpha /= count;
                if (alpha < 0) alpha = 0;
                if (alpha > 255) alpha = 255;
                (vertex++)->color[3] = alpha;
                (vertex++)->color[3] = alpha;
                index += 2;
            }
        }
    }
    guScale(matrix, 0.5f, 0.5f, 0.5f);
    EMIT(0xDA380000, matrix++);
    EMIT(0xDE000000, D_801B49D0);
    EMIT(0xFA000000, ((u32)(u8)ribbon->color[0] << 24) |
                     ((u32)(u8)ribbon->color[1] << 16) |
                     ((u32)(u8)ribbon->color[2] << 8) | (u8)ribbon->color[3]);
    func_000ff6a4(ribbon, &cursor, buffer);
    EMIT(0xD8380002, 0x40);
    *list = cursor;
    *matrices = matrix;
}
