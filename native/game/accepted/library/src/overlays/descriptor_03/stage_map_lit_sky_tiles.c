/*
 * Draw the sky using the map's directional and ambient lights.
 * Map flag 0x400 selects an 8 by 8 grid of translated D_801ABB80 meshes.
 */
#include "game/ovl03_map_draw.h"
#include "game/stage_map_resources.h"
#include "common/types.h"
#include "game/combat_draw_commands.h"

typedef struct { u8 pad[0x11C]; void *image; } SkyScene;
extern void *D_801ABA58;
#define D_801ABA58 ((SkyScene *)D_801ABA58)
extern u16 gCardMatrixCount;
extern u8 D_800E7AB8[];
#include "game/ovl03_map_data.h"
extern CombatDrawCommand D_801ABC50[], D_801ABCB0[];
extern Ovl03Vertex D_801ABB80[];
extern Ovl03Lights D_801ABA40;
extern void guMtxIdent(void *matrix);
extern void guTranslate(void *matrix, float x, float y, float z);

#define LOAD_SKY_TILE(tile) { \
    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_801ABA58->image); \
    COMBAT_DRAW_PAIR(0xF5100000, 0x07000000 | (tile)); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF3000000, 0x077FF100); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR(0xF5101000, (tile)); \
    COMBAT_DRAW_PAIR(0xF2000000, 0x0007C0FC); \
}

void func_000F1EE4(DynE *pool)
{
    s32 row, column;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDB020000, 0x18);
    COMBAT_DRAW_PAIR(0xDC08060A, (u32)D_801ABA40.col);
    COMBAT_DRAW_PAIR(0xDC08090A, (u32)D_801ABA40.acol);
    if (!(D_8018F810[D_800E7AB8[0]].flags & 0x400)) {
        guMtxIdent(&pool->mtx[gCardMatrixCount]);
        COMBAT_DRAW_PAIR(0xDA380003, (u32)&pool->mtx[gCardMatrixCount++] - 0x80000000U);
        LOAD_SKY_TILE(0x1BC5E);
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801ABC50);
    } else {
        LOAD_SKY_TILE(0x18050);
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801ABCB0);
        for (row = 0; row < 8; row++) {
            for (column = 0; column < 8; column++) {
                guTranslate(&pool->mtx[gCardMatrixCount], column * 8 - 32, 0.0f, row * 8 - 32);
                COMBAT_DRAW_PAIR(0xDA380003, (u32)&pool->mtx[gCardMatrixCount++] - 0x80000000U);
                COMBAT_DRAW_PAIR(0x0100D01A, (u32)D_801ABB80);
                COMBAT_DRAW_PAIR(0x06120200, 0x00120006);
                COMBAT_DRAW_PAIR(0x0612060A, 0x00120A02);
                COMBAT_DRAW_PAIR(0x06140402, 0x00140208);
                COMBAT_DRAW_PAIR(0x0614080A, 0x00140A04);
                COMBAT_DRAW_PAIR(0x06160806, 0x0016060C);
                COMBAT_DRAW_PAIR(0x06160C0E, 0x00160E08);
                COMBAT_DRAW_PAIR(0x06180A08, 0x0018080E);
                COMBAT_DRAW_PAIR(0x06180E10, 0x0018100A);
            }
        }
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
