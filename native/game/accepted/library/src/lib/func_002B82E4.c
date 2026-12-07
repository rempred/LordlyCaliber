#include "game/dispatch_ribbon.h"

void func_002B82E4(DispatchRibbon *ribbon, s32 buffer)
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
