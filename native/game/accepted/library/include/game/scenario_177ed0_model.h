#ifndef OB64_GAME_SCENARIO_177ED0_MODEL_H
#define OB64_GAME_SCENARIO_177ED0_MODEL_H

#include "game/combat_draw.h"
#include "game/combat_draw_commands.h"

typedef struct {
    u8 count, red, green, blue, first;
} ModelParts;

typedef struct {
    float scale[3], rotate[3], translate[3];
} ModelPose;

extern CombatDrawVertex D_80219BB8[8];
extern CombatDrawCommand D_80219C38[2], D_80219C48[12], D_80219CD0[24];
extern ModelPose D_80219D90[7];
extern u8 D_80219E8C[24][2];
extern ModelParts D_80219EBC[7];
extern u8 D_80219EEC[6];

#endif
