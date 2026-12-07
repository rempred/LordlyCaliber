#include "game/ovl08_effect_record.h"
#include "game/ovl08_map_effect.h"

typedef struct {
    u8 timer, pad[3];
    s32 callback[2];
    u8 *image, *palette;
    float x, y, scale_x, scale_y;
    u8 *layer;
} ScaleEffect;

typedef struct {
    u8 next, kind, state, pad;
    u8 *owner;
    ScaleEffect animation;
} ScaleEffectSlot;

extern u8 D_801FD190[];
struct Ovl08ScaledSprite;
extern void func_0014BCE4(struct Ovl08ScaledSprite *sprite);

void func_00149DB0(Rec149 *entry)
{
    ScaleEffectSlot *slot = (ScaleEffectSlot *)entry;
    ScaleEffect *anim = &slot->animation;
    s32 count;
    switch (slot->state) {
    case 2:
        func_00145DC8(anim->callback, (s32)func_0014BCE4);
        func_00145DD0(anim->callback, (s32)(slot->owner + 0x10));
        anim->palette = D_801FD190;
        anim->x = anim->scale_x = anim->scale_y = 0;
        anim->y = 13;
        anim->image = func_001457B0(0x0216BBE2, 0, 0);
        *(s32 **)(slot->owner + 0x2C) = anim->callback;
        anim->layer = slot->owner + 0x68;
        anim->layer[0x13] = anim->layer[0x14] = anim->layer[0x15] = 0;
        anim->timer = 0;
        slot->state = 3;
        /* fall through */
    case 3:
        count = 0;
        anim->scale_x += 0.1f;
        if (anim->scale_x > 1.5f) {
            anim->scale_x = 1.5f;
            count++;
        }
        anim->scale_y += 0.1f;
        if (anim->scale_y > 1.5f) {
            anim->scale_y = 1.5f;
            count++;
        }
        if (anim->layer[0x16] < 24)
            anim->layer[0x16] = 0;
        else
            anim->layer[0x16] -= 24;
        if (anim->layer[0x13] >= 232)
            anim->layer[0x13] = 255;
        else
            anim->layer[0x13] += 24;
        anim->layer[0x14] = anim->layer[0x15] = anim->layer[0x13];
        if ((anim->timer == 0) | (anim->timer == 6))
            func_0014A7D8(2, (s32)slot->owner);
        anim->timer++;
        if (count == 2) {
            anim->layer[0x16] = 0;
            anim->layer[0x13] = anim->layer[0x14] = anim->layer[0x15] = 255;
            anim->timer = 0;
            slot->state = 4;
        }
        break;
    case 4:
        if (++anim->timer >= 4) {
            *(u16 *)(slot->owner + 4) |= 0x10;
            anim->layer[0x16] = 255;
            anim->timer = 0;
            slot->state = 5;
        }
        break;
    case 5: {
        s32 finished;
        finished = 0;
        anim->scale_x -= 0.1f;
        if (anim->scale_x < 0) {
            anim->scale_x = 0;
            finished++;
        }
        anim->scale_y -= 0.1f;
        if (anim->scale_y < 0) {
            anim->scale_y = 0;
            finished++;
        }
        if (anim->layer[0x16] < 24)
            anim->layer[0x16] = 0;
        else
            anim->layer[0x16] -= 24;
        if (finished) {
            anim->timer = 0;
            anim->scale_x = anim->scale_y = 0;
            if (*(s32 **)(slot->owner + 0x2C) == anim->callback)
                *(s32 **)(slot->owner + 0x2C) = 0;
            slot->state = 6;
        }
        break;
    }
    case 6:
        if (++anim->timer >= 4) {
            *(u16 *)(slot->owner + 4) |= 4;
            func_00145290(anim->image);
            slot->state = 1;
        }
        break;
    }
}
