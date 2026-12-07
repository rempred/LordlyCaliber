#ifndef OB64_OVL08_EFFECT_KEYS_H
#define OB64_OVL08_EFFECT_KEYS_H
#include "common/types.h"

typedef struct {
    u8 t;
    u8 pad[3];
    float x;
    float y;
} Key145;

s32 func_00146F08(u8 *effect, Key145 *keys, u8 count, u8 end);
#endif
