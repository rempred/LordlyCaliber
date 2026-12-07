#include "game/dispatch_ribbon.h"

extern void func_002B7D50(u8 *record, s32 buffer);
extern const double D_80243D98;
extern u8 D_80243BC0[];
void guScale(void *matrix, float x, float y, float z);

#define EMIT(word0, word1) {       \
    CombatDrawCommand *command = cursor++;  \
    command->first = (word0);          \
    command->second = (u32)(word1);    \
}

void func_002B8394(DispatchRibbon *ribbon, CombatDrawCommand **list, RibbonMatrix **matrices, s32 buffer, float scale_x, float scale_y)
{
    CombatDrawCommand *cursor = *list;
    RibbonMatrix *matrix = *matrices;
    {
        RibbonVertex *base = ribbon->base;
        RibbonVertex *vertex = ribbon->vertices[buffer];
        RibbonVertex *end = vertex + ribbon->visible;
        if (ribbon->shade) {
            for (;;) {
                if (vertex < end) {
                    u8 alpha = base->color[3];
                    (vertex++)->color[3] = alpha;
                    (vertex++)->color[3] = alpha;
                    base += 2;
                } else {
                    break;
                }
            }
        }
    }
    func_002B7D50((u8 *)ribbon, buffer);
    func_002B7EDC(ribbon, buffer);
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
    guScale(matrix, scale_x * D_80243D98, scale_y * D_80243D98, 0.5f);
    EMIT(0xDA380000, matrix++);
    EMIT(0xDE000000, D_80243BC0);
    func_002B7950(ribbon, &cursor, buffer);
    EMIT(0xD8380002, 0x40);
    *list = cursor;
    *matrices = matrix;
}
