/*
 * Compute yaw and tilt for the Pedra model viewer.
 * A ready Pedra spins with a sine curve. Other models advance two degrees
 * per call and tilt according to their remaining timer.
 */
#include "game/scenario_177ed0.h"

extern float sinf(float);
extern s32 D_80219EE0;
extern const double D_8021CA30;

void func_0017A504(ScenarioSlot177 *slot, float *angle, float *radius) {
    if (slot->intensity == 160) {
        *angle = sinf(((D_80219EE0 % 72) / 72.0f * 90.0f) * D_8021CA30) * 540.0f;
        *radius = 0.0f;
    } else {
        slot->angle = slot->angle + 2.0f > 360.0f ? 0.0f : slot->angle + 2.0f;
        *angle = slot->angle;
        *radius = D_801F1060[slot->unit] / 168.0f * 30.0f + 10.0f;
    }
}
