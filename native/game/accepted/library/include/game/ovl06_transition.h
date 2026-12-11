#ifndef OB64_GAME_OVL06_TRANSITION_H
#define OB64_GAME_OVL06_TRANSITION_H

#include "common/types.h"

typedef struct {
    u16 state;
    u8 reserved[14];
    s16 current;
    s16 elapsed;
    s16 duration;
    s16 start;
    s16 end;
} SpriteTransition;

typedef struct {
    u16 state;
    u8 reserved[10];
    s16 current;
    s16 elapsed;
    s16 duration;
    s16 start;
    s16 end;
} EffectTransition;

void func_801B0C50(SpriteTransition *transition);
void func_801B0ECC(EffectTransition *transition);
void func_801B129C(EffectTransition *transition);

#endif
