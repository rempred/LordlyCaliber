#include "game/dispatch_view.h"

void guScale(void *, float, float, float);
extern float D_801B954C, D_801B9550, D_801B9554, D_801B9558, D_801B955C, D_801B9560;
extern float D_801B9564, D_801B9568;

void func_001E88F4(void)
{
    u16 normalization;

    func_000228d0(D_801969B0, &normalization, D_801B9568, 4.0f / 3.0f, 1.0f, 4000.0f, 1.0f);
    func_000210c0(D_801969B0 + 1, D_801B954C, D_801B9550, D_801B9554,
                  D_801B9558, D_801B955C, D_801B9560, 0.0f, 1.0f, 0.0f);
    guScale(D_801969B0 + 2, D_801B9564, D_801B9564, D_801B9564);
    COMBAT_DRAW_PAIR(0xDB0E0000, normalization);
    COMBAT_DRAW_PAIR(0xDA380007, (u32)D_801969B0++);
    COMBAT_DRAW_PAIR(0xDA380005, (u32)D_801969B0++);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)D_801969B0++);
}
