#ifndef OB64_GAME_LOADER_2447A0_VERTEX_H
#define OB64_GAME_LOADER_2447A0_VERTEX_H

#include "game/loader_2447a0.h"
#include "game/combat_draw_commands.h"

typedef struct {
    s16 x, y;
    u8 pad04[8], red, green, blue, alpha;
} Loader244Vertex;

extern Loader244Vertex *D_80197178;
extern void memset_00023780(void *destination, s32 size);
void func_00248134(s32 radiusX, s32 radiusY, s32 centerX, s32 centerY, s32 alpha);

static inline void set_vertex(Loader244Vertex *vertex, s16 x, s16 y, s32 alpha)
{
    memset_00023780(vertex, sizeof(*vertex));
    vertex->x = x;
    vertex->y = y;
    vertex->red = 0;
    vertex->green = 0;
    vertex->blue = 0;
    vertex->alpha = alpha;
}

#endif
