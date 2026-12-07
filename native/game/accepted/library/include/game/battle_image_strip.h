#ifndef OB64_BATTLE_IMAGE_STRIP_H
#define OB64_BATTLE_IMAGE_STRIP_H

#include "common/types.h"
#include "game/combat_draw_commands.h"

typedef struct { u16 v[8]; } Vtx1F8;
void bzero(void *, int);
u32 func_00201E38(int, u32);
u32 func_00201E9C(int, u32);

static inline void write_strip_vertex(Vtx1F8 *v, s16 x, s16 y, int u, int t)
{
    bzero(v, 16);
    v->v[0] = x;
    v->v[1] = y;
    v->v[4] = (u32)u * 64;
    v->v[5] = (u32)t * 64;
    ((u8 *)v)[15] = 255;
}

#define XBOUND(width) COMBAT_DRAW_FIELD(((width) - 1) * 4, 12, 12)
#define YBOUND(row) COMBAT_DRAW_FIELD((row) * 4, 0, 12)
#define LINE(bytes) COMBAT_DRAW_FIELD(((bytes) + 7) >> 3, 9, 9)

#endif
