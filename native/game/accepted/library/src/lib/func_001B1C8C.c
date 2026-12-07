#include "game/scenario_1a9290.h"
#include "game/scenario_item_effect.h"

void func_001B1C8C(void)
{
    ScenarioItemEffect *effects = D_80214EC0;
    u8 count = func_00045440(effects[0].item) == 2 ? 5 : 1;
    s32 i;
    for (i = 0; i < count; i++) {
        ScenarioItemEffect *effect;
        u8 tick;
        if (D_80214EC0[0].enabled) {
            effect = D_80214EC0 + i * 2;
            if (effect->value == 0x7FFF) continue;
            tick = effect->tick;
            if (tick < 48U) {
                if (tick < 16U) {
                    effect->intensity = effect->intensity + 16 < 256 ? (u16)effect->intensity + 16 : 255;
                } else if (tick >= 32U) {
                    effect->intensity = effect->intensity - 16 >= 0 ? (u16)effect->intensity - 16 : 0;
                }
                if (tick < 24U) effect->y += effect->tick % 2U;
                else if (tick >= 32U) D_80214EC0[1].enabled = 1;
            }
            effect->frame = ((u32)effect->tick / 3) & 3;
            effect->tick++;
        }
        if (D_80214EC0[1].enabled) {
            effect = (D_80214EC0 + 1) + i * 2;
            if (effect->value == 0x7FFF) continue;
            tick = effect->tick;
            if (tick < 64U) {
                if (tick < 12U) {
                    effect->intensity = effect->intensity + 22 < 256 ? (u16)effect->intensity + 22 : 255;
                } else if (tick >= 49U) {
                    effect->intensity = effect->intensity - 16 >= 0 ? (u16)effect->intensity - 16 : 0;
                }
                if (effect->item < 4U) {
                    if (tick < 10U) effect->y--;
                    else if (tick < 12U) effect->y++;
                } else if (tick < 12U) {
                    if (effect->value <= 0) effect->y += tick % 2U;
                    else effect->y -= tick % 2U;
                } else if (tick < 16U) {
                    if (effect->value > 0) effect->y += tick % 2U;
                    else effect->y -= tick % 2U;
                }
                if (tick == 48) D_80214F50 = 18;
            } else {
                D_80214F68 = 0;
            }
            effect->tick++;
        }
    }
}
