#ifndef OB64_OVL08_MAP_EFFECT_H
#define OB64_OVL08_MAP_EFFECT_H
#include "game/ovl08_resource_slots.h"

typedef struct {
    u8 padding[0x16];
    u8 alpha;
} Ovl08EffectLayer;

typedef struct {
    void *unit;
    u16 flags;
    u8 pad_06[6];
    u8 alpha;
    u8 pad_0d[0x68 - 0x0d];
    Ovl08EffectLayer layer;
    u8 pad_7f[0xb4 - 0x7f];
    s32 *callback;
} Ovl08EffectOwner;

typedef struct {
    u8 timer;
    u8 pad[3];
    s32 callback[2];
    float x, y;
    u8 *image;
    u8 alpha;
    Ovl08EffectLayer *layer;
} Ovl08EffectAnimation;

typedef struct {
    u8 next, kind, state, pad;
    Ovl08EffectOwner *owner;
    Ovl08EffectAnimation animation;
} Ovl08MapEffect;

typedef struct {
    u8 threshold, image;
} Ovl08FrameKey;
typedef struct {
    Ovl08FrameKey keys[5];
} Ovl08FrameSequence;

extern u8 D_801FD1E0[];
extern const Ovl08FrameSequence D_801FD9D4;
u8 *func_00145818(u32 key, u8 index, u8 variant);
void func_00145DC8(s32 *dest, s32 value);
void func_00145DD0(void *state, s32 value);
struct Ovl08ImageSprite;
void func_0014C354(struct Ovl08ImageSprite *sprite);
#endif
