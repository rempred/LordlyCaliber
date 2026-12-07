#include "game/ovl08_effect_record.h"
#include "game/ovl08_map_effect.h"

void func_0014A0E4(Rec149 *entry)
{
    Ovl08MapEffect *effect = (Ovl08MapEffect *)entry;
    Ovl08EffectAnimation *anim = &effect->animation;
    u32 i;
    switch (effect->state) {
    case 2:
        for (i = 0; i < 3; i++) {
            func_001457B0(0x0218E9B4, 5, D_801FD1E0[i]);
        }
        anim->layer = &effect->owner->layer;
        func_00145DC8(anim->callback, (s32)func_0014C354);
        func_00145DD0(anim->callback, (s32)effect->owner + 0x10);
        anim->alpha = 255;
        anim->x = 0;
        anim->y = 13;
        effect->owner->callback = anim->callback;
        anim->timer = 0;
        {
            Ovl08EffectOwner *owner = effect->owner;
            anim->layer->alpha = 0;
            owner->alpha = 0;
        }
        effect->state = 3;
        /* fall through */
    case 3:
        if (anim->alpha < 10)
            anim->alpha = 0;
        else
            anim->alpha -= 10;
        {
            s32 frame = ++anim->timer;
            Ovl08FrameSequence sequence = D_801FD9D4;
            s32 lo = 0, hi = 4;
            while (lo < hi) {
                s32 mid = (lo + hi) / 2;
                if (frame < sequence.keys[mid + 1].threshold)
                    hi = mid;
                else
                    lo = mid + 1;
            }
            anim->image = func_00145818(0x0218E9B4, 5, sequence.keys[lo].image);
        }
        if (anim->timer == 9) {
            Ovl08EffectOwner *owner = effect->owner;
            anim->layer->alpha = 255;
            owner->alpha = 255;
        }
        if (!anim->alpha) {
            if (effect->owner->callback == anim->callback)
                effect->owner->callback = 0;
            anim->timer = 0;
            effect->state = 4;
        }
        break;
    case 4:
        if (++anim->timer >= 5) {
            for (i = 0; i < 3; i++) {
                func_00145290(func_00145818(0x0218E9B4, 5, D_801FD1E0[i]));
            }
            effect->owner->flags |= 0x20;
            effect->state = 1;
        }
        break;
    }
}
