#ifndef OB64_SCENARIO_1B_REWARDS_H
#define OB64_SCENARIO_1B_REWARDS_H

#include "common/types.h"

typedef struct {
    u8 count;
    u8 padding[3];
} ScenarioSoldierTarget;

extern u16 D_8021C740;
extern s32 D_8021C744;
extern ScenarioSoldierTarget D_8021C748;
extern u8 D_8021C74C;

#endif
