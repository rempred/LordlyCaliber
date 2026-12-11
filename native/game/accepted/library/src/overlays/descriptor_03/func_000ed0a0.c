#include "common/types.h"
#include "game/combat_draw_commands.h"

typedef struct { s32 m[4][4]; } MtxEB;
typedef struct {
    u8 pad00[0x22];
    s16 displacement;
    s16 angle;
    u8 alpha;
} RingState;
typedef struct {
    u32 pad00[2];
    MtxEB *matrices;
} RingMatrixPool;

extern RingState *D_801AB850;
extern RingMatrixPool *g_active_frame_buffers;
extern u16 gCardMatrixCount;
extern MtxEB D_801AD350[8], D_801AD310, D_801AD2D0;
extern CombatDrawCommand D_801AB8B8[], D_801AB918[];
extern u8 func_000ed414(u8 mode, float angle);
extern void guTranslate(MtxEB *matrix, float x, float y, float z);
extern void guRotate(void *matrix, float angle, float x, float y, float z);
extern void func_00028740(void *left, void *right, void *out);

#define MATRIX_ADDRESS(matrix) ((u32)((u8 *)(matrix) - 0x80000000U))

void func_000ed0a0(void)
{
    MtxEB rotation, *translation;
    s32 index;
    u8 mode = 0;
    float offset, angle;
    if (!D_801AB850->alpha) return;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801AB8B8);
    if (D_801AB850->alpha < 255) {
        COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | D_801AB850->alpha);
        COMBAT_DRAW_PAIR(0xE200001C, 0x004041C8);
    }
    translation = &g_active_frame_buffers->matrices[gCardMatrixCount++];
    angle = D_801AB850->displacement * 0.5f;
    angle = angle * angle * 0.6f;
    guTranslate(translation, 0.0f, -12.0f - angle, 0.0f);
    for (index = 0; index < 8; index++) {
        angle = D_801AB850->angle + index * 22.5f;
        while (angle > 360.0f) angle -= 360.0f;
        mode = func_000ed414(mode, angle);
        guRotate(&rotation, angle, 0.0f, 1.0f, 0.0f);
        func_00028740(&rotation, &D_801AD350[index], &g_active_frame_buffers->matrices[gCardMatrixCount]);
        COMBAT_DRAW_PAIR(0xDA380003, MATRIX_ADDRESS(&g_active_frame_buffers->matrices[gCardMatrixCount++]));
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801AB918);
        angle += 90.0f;
        while (angle > 360.0f) angle -= 360.0f;
        mode = func_000ed414(mode, angle);
        COMBAT_DRAW_PAIR(0xDA380001, MATRIX_ADDRESS(translation));
        COMBAT_DRAW_PAIR(0xDA380001, MATRIX_ADDRESS(&D_801AD310));
        COMBAT_DRAW_PAIR(0xDA380001, MATRIX_ADDRESS(&D_801AD2D0));
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801AB918);
    }
}
