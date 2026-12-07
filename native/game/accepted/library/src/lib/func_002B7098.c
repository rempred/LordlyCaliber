#include "game/dispatch_ribbon.h"

extern void memset_00023780(void *destination, s32 bytes);

static __inline__ void set_vertex(RibbonVertex *vertex, s16 x, s16 y, s32 style)
{
    memset_00023780(vertex, sizeof(*vertex));
    vertex->x = x;
    vertex->y = y;
    switch (style) {
    case 0:
        vertex->color[0] = 100; vertex->color[1] = 120; vertex->color[2] = 250;
        break;
    case 1:
        vertex->color[0] = 255; vertex->color[1] = 50; vertex->color[2] = 50;
        break;
    case 2:
        vertex->color[0] = 50; vertex->color[1] = 255; vertex->color[2] = 100;
        break;
    case 3:
        vertex->color[0] = 200; vertex->color[1] = 100; vertex->color[2] = 180;
        break;
    }
    vertex->color[3] = 112;
}

void func_002B7098(float **edges, s32 count, RibbonVertex *cursor, s32 style)
{
    RibbonVertex *next = cursor;
    s32 index;
    for (index = 0; index < count; index++) {
        s32 x0 = func_00011170(2.0f * edges[0][index]);
        s32 y0 = func_00011170(2.0f * edges[1][index]);
        s32 x1 = func_00011170(2.0f * edges[2][index]);
        s32 y1 = func_00011170(2.0f * edges[3][index]);
        set_vertex(next++, x0, -y0, style);
        set_vertex(next++, x1, -y1, style);
    }
}
