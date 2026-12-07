#include "game/scenario_17f9c0.h"
#include "game/sound_channel_services.h"

extern SoundChannel D_800EB290;

void func_00181FF0(void)
{
    Ovl17F9C0Ctx *state = D_8021AF00;
    if (state->timer == 0) {
        func_0003fb94(&D_800EB290, 0x288);
    }
    D_8021AF00->timer++;
    state->alphaPtr = &D_8021AF00->alpha;
    state->unk10 = 0;
    state->unk14 = 38;
    func_00181520();
    if (D_8021AF00->timer >= 50) {
        D_8021AF04 = 1;
    } else {
        D_8021AF04 = 4;
    }
}
