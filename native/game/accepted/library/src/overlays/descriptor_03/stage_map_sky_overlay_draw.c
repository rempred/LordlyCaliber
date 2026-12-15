/*
 * Draw the textured quad placed at the map's fogX and fogZ coordinates.
 * Scale its color by D_8018F530 and submit the D_801ABD58 display list.
 */
#include "game/ovl03_map_draw.h"
#include "common/types.h"
#include "game/combat_draw_commands.h"


extern u16 gCardMatrixCount;
typedef struct { u8 pad[0x120]; void *image; } Scene;
extern void *D_801ABA58;
#define D_801ABA58 ((Scene *)D_801ABA58)
extern CombatDrawCommand D_801ABD58[];
extern u32 D_8018F530;
extern void guTranslate(void *matrix, float x, float y, float z);

#define CLAMP_CHANNEL(value) ({ \
    u8 component = (value); \
    if (component < 32) component = 32; \
    component; \
})

void func_000F2478(DynE *pool, float x, float z)
{
    guTranslate(&pool->mtx[gCardMatrixCount], x, 0.0f, z);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)&pool->mtx[gCardMatrixCount++] - 0x80000000);
    COMBAT_DRAW_PAIR(0xFD900000, (u32)D_801ABA58->image);
    COMBAT_DRAW_PAIR(0xF5900000, 0x07094250);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x070FF400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5800400, 0x00094250);
    COMBAT_DRAW_PAIR(0xF2000000, 0x0007C07C);
    {
        CombatDrawCommand *packet;
        u32 level;
        packet = g_display_list_cursor++;
        packet->first = 0xFA000000;
        level = D_8018F530;
        packet->second = (u32)CLAMP_CHANNEL((level * 185) >> 16) << 24
                       | (u32)CLAMP_CHANNEL((level * 75) >> 15) << 16
                       | (u32)CLAMP_CHANNEL((level * 35) >> 16) << 8 | 190;
    }
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801ABD58);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
