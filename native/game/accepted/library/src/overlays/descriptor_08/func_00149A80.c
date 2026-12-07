#include "game/ovl08_effect_record.h"
#include "game/ovl08_map_effect.h"
#include "game/ovl08_matrix_sprite.h"

typedef struct {
    u8 initial_radius, pad;
    s16 angle;
} ParticleStart;
typedef struct {
    u8 phase, radius;
} ParticleState;
typedef struct {
    u8 start, count;
    ParticleState particles[8];
    Ovl08PointSprite sprite;
} ParticleAnimation;
typedef struct {
    u8 next, kind, state, pad;
    Ovl08EffectOwner *owner;
    ParticleAnimation animation;
} ParticleSlot;

extern ParticleStart D_801FD1B0[];
extern u8 D_801FD190[];
extern s32 rand(void);
extern float sinf(float angle), func_00020bf0(float angle);
extern void func_0014C004(Ovl08PointSprite *sprite);

void func_00149A80(Rec149 *entry)
{
    ParticleSlot *slot = (ParticleSlot *)entry;
    ParticleAnimation *anim = &slot->animation;
    s32 index;
    u32 angle_index, completed;
    switch (slot->state) {
    case 2: {
        u32 index;
        u32 angle_index;
        {
            u32 initial;
            do {
                u32 first = rand();
                u32 second = rand();
                u32 bits = ((first << 18) & 0x0C000000U) | (second << 15) | (u32)rand();
                initial = bits >> 5;
                initial &= 15;
            } while (initial >= 12);
            anim->start = initial;
        }
        anim->count = 0;
        angle_index = anim->start;
        for (index = 0; index < 8; index++) {
            anim->particles[index].phase = 0;
            anim->particles[index].radius = D_801FD1B0[angle_index].initial_radius;
            if (++angle_index >= 12)
                angle_index = 0;
        }
        func_00145DC8(&anim->sprite.base.callback, (s32)func_0014C004);
        func_00145DD0(&anim->sprite, (s32)slot->owner + 0x10);
        slot->owner->callback = &anim->sprite.base.callback;
        {
            u32 index;
            for (index = 0; index < 8; index++) {
                anim->sprite.points[index].alpha = 0;
                anim->sprite.points[index].x = anim->sprite.points[index].y = 0;
            }
        }
        anim->sprite.palette = D_801FD190;
        anim->sprite.image = (Ovl08Image *)func_001457B0(0x0216BBE2, 1, 1);
        slot->state = 3;
    }
        /* fall through */
    case 3: {
        float angle_scale = 57.295776f;
        angle_index = anim->start;
        completed = 0;
        for (index = 0; index < anim->count; index++) {
            ParticleAnimation *point_base =
                (ParticleAnimation *)((u32)anim + index * sizeof(Ovl08SpritePoint));
            ParticleAnimation *state_base =
                (ParticleAnimation *)((u32)anim + index * sizeof(ParticleState));
            if (state_base->particles[0].phase != 2) {
                float angle;
                s32 alpha = point_base->sprite.points[0].alpha;
                switch (state_base->particles[0].phase) {
                case 0:
                    alpha += 32;
                    if (alpha >= 255) {
                        alpha = 255;
                        state_base->particles[0].phase++;
                    }
                    point_base->sprite.points[0].alpha = alpha;
                    break;
                case 1:
                    alpha -= 32;
                    if (alpha <= 0) {
                        alpha = 0;
                        state_base->particles[0].phase++;
                    }
                    point_base->sprite.points[0].alpha = alpha;
                    break;
                }
                angle = D_801FD1B0[angle_index].angle * angle_scale;
                point_base->sprite.points[0].x = func_00020bf0(angle) * state_base->particles[0].radius;
                point_base->sprite.points[0].y = sinf(angle) * state_base->particles[0].radius + 16;
                state_base->particles[0].radius += 2;
            }
            if (++angle_index >= 12)
                angle_index = 0;
        }
        if (completed < 8) {
            if (anim->count < 8)
                anim->count++;
        } else {
            anim->start = 0;
            if (slot->owner->callback == &anim->sprite.base.callback)
                slot->owner->callback = 0;
            slot->state = 4;
        }
        break;
    }
    case 4:
        if (++anim->start >= 4) {
            func_00145290(anim->sprite.image);
            slot->state = 1;
        }
        break;
    }
}
