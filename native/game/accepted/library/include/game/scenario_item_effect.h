#ifndef OB64_GAME_SCENARIO_ITEM_EFFECT_H
#define OB64_GAME_SCENARIO_ITEM_EFFECT_H
#include "common/types.h"

typedef struct {
    u16 item;
    s16 x, y;
    u8 frame, pad07;
    s16 intensity;
    u8 tick, enabled;
    s16 value;
} ScenarioItemEffect;
extern ScenarioItemEffect D_80214EC0[];
extern u8 D_80214F50, D_80214F68;
extern u8 item_get_target_mode(s32 item);
#endif
