#include "game/scenario_loader_165fc0.h"
#include "common/matrix_float.h"
#include "common/types.h"
#include "game/combat_draw_commands.h"

extern u8 *D_8021EF00;
extern u16 D_800C4BE4;
extern u8 D_8021F108[];
extern struct MatrixBuffers { u8 pad0[8]; u8 (*matrices)[64]; } *g_active_frame_buffers;
void guTranslateF(float matrix[4][4], float x, float y, float z);
void guMtxCatF(float first[4][4], float second[4][4], float result[4][4]);
void guMtxF2L(float matrix[4][4], void *fixed);

static __inline__ u32 cycle_phase(u8 value)
{
    return value % 30U;
}

void func_0016E548(float matrix[4][4], float x, float z, float angle)
{
    float translation[4][4], rotation[4][4];
    u8 tick;
    u32 phase;
    float spin, offset;
    tick = D_8021EF00[0x64];
    tick &= 0x7F;
    spin = tick * 6.0f;
    phase = cycle_phase(tick);
    if ((u8)phase < 15)
        offset = (u8)phase * 0.4f;
    else
        offset = (29 - (u8)phase) * 0.4f;
    guTranslateF(translation, x, 0.0f, z);
    guMtxCatF(translation, matrix, matrix);
    func_00028900(rotation, angle, 0.0f, 1.0f, 0.0f);
    guMtxCatF(rotation, matrix, matrix);
    guTranslateF(translation, 0.0f, 0.0f, -offset);
    guMtxCatF(translation, matrix, matrix);
    func_00028900(rotation, spin, 0.0f, 0.0f, 1.0f);
    guMtxCatF(rotation, matrix, matrix);
    guMtxF2L(matrix, g_active_frame_buffers->matrices[D_800C4BE4]);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)g_active_frame_buffers->matrices[D_800C4BE4++] - 0x80000000);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8021F108);
}
