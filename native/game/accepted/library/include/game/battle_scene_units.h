#ifndef OB64_GAME_BATTLE_SCENE_UNITS_H
#define OB64_GAME_BATTLE_SCENE_UNITS_H

#include "game/combat_selector.h"

typedef struct {
    short position[3];
    unsigned short variant;
    short bounds[4];
    unsigned short flags;
    unsigned char pad12[2];
    Func001F0E64Record pose;
    unsigned char pad60[4];
} BattleSceneUnit;

void func_001FB32C(void);
void func_001FDEC8(unsigned char *unit, unsigned char *tint);

typedef struct {
    unsigned char unknown00[4];
    int scaled[3];
    unsigned char unknown10[8];
    int kind;
    short position[3];
    unsigned char unknown22[6];
    short initial[3];
    unsigned char unknown2E[9];
    unsigned char flag;
    unsigned char color[3];
    unsigned char second_color[3];
} EffectPosition;

void *battle_effect_init_position(EffectPosition *effect, int kind, int x, int y, int z);

#endif
