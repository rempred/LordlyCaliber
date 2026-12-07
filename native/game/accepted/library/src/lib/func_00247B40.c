#include "game/loader_2447a0_entries.h"
#include "game/loader_2447a0_state.h"
#include "game/loader_2447a0_frame.h"

extern u16 gCardMatrixCount, D_800E79E0;
extern u8 (*D_801969B0)[64];
extern float D_801D7EF4[2];
extern void func_000225d0(void *matrix, float left, float right, float bottom, float top, float near, float far, float scale);
extern void guTranslate(void *matrix, float x, float y, float z);
extern void func_00246FDC(void);

void func_00247B40(Loader244Frame *frame)
{
    D_801969B0 = &frame->matrices[gCardMatrixCount];
    D_80197178 = &frame->vertices[D_800E79E0];
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000 | (D_801D7EE0.top < 0 ? 0 : (s32)(D_801D7EE0.top * 4.0f) & 0xFFF),
                     0x004FC000 | (D_801D7EE0.bottom - 1 == 240 ? 956 : (s32)((D_801D7EE0.bottom - 1) * 4.0f) & 0xFFF));
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_00247320();
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000225d0(D_801969B0, -160.0f, 160.0f, -120.0f, 120.0f, 1.0f, 100.0f, 1.0f);
    guTranslate(D_801969B0 + 1, D_801D7EF4[0] - 160.0f, 120.0f - D_801D7EF4[1], -10.0f);
    COMBAT_DRAW_PAIR(0xDA380007, (u32)D_801969B0++);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)D_801969B0++);
    func_00248410(D_801D7EE0.counter);
    func_00246FDC();
    gCardMatrixCount += D_801969B0 - &frame->matrices[gCardMatrixCount];
    D_800E79E0 += D_80197178 - &frame->vertices[D_800E79E0];
}
