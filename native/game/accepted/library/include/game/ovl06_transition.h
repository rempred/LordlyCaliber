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

void func_000FDC9C(SpriteTransition *transition);
void func_000FDF18(EffectTransition *transition);
void func_000FE2E8(EffectTransition *transition);

#endif
