#include "common/types.h"
#include "game/combat_draw.h"

typedef struct {
    u8 reserved[0x48];
    u16 flags;
    s16 extent, angle;
    s16 id;
} Panel;

typedef struct {
    u8 reserved[0x18];
    Panel panel;
} Entity;

extern Entity *D_801EFE48;
extern CombatDrawVertex *D_80197178;
extern const double D_801F04A0, D_801F04A8;
extern const double D_801F04B0, D_801F04B8, D_801F04C0, D_801F04C8;
float sinf(float);
float func_00020bf0(float);
extern int __builtin_abs(int);

#define SLICE_ANGLE(slice, degrees, radians) ((((slice) / 4) / (degrees)) * (radians))

static inline void set_end(s16 index)
{
    D_80197178[index].x = D_80197178[index + 1].x = 0;
    D_80197178[index].y = D_80197178[index + 1].y = -5;
}

void func_0023DCC0(s32 id)
{
    Panel *panel = &D_801EFE48[id].panel;
    float angle = (panel->angle / D_801F04A0) * D_801F04A8;
    s16 radius, index;
    float clamp_angle = 1.518436431884765625f;

    if (panel->flags & 2) {
        index = 0;
        radius = __builtin_abs((s32)panel->extent);
        for (; index < 62; index += 2) {
            if (index > 0)
                radius -= 4;
            {
                double base_angle = angle;
                s32 slice = index;
                float scale = radius;
                float pair_angle = base_angle - SLICE_ANGLE(slice, D_801F04B0, D_801F04B8);
                s16 x = scale * sinf(pair_angle);
                s16 y = scale * func_00020bf0(pair_angle);
                D_80197178[index].x = x;
                D_80197178[index + 1].x = x;
                D_80197178[index].y = y;
                D_80197178[index + 1].y = y;
                if (panel->angle < 0) {
                    pair_angle = (double)clamp_angle - SLICE_ANGLE(slice, D_801F04B0, D_801F04B8);
                    y = scale * func_00020bf0(pair_angle);
                    if (D_80197178[index].y < y) {
                        D_80197178[index].y = y;
                        D_80197178[index + 1].y = y;
                    }
                }
            }
        }
        set_end(index);
    } else if (panel->flags & 1) {
        radius = 0;
        set_end(0);
        for (index = 2; index < 64; index += 2) {
            radius += 4;
            {
                double base_angle = angle;
                s32 slice = 64 - index;
                float scale = radius;
                float pair_angle = base_angle - SLICE_ANGLE(slice, D_801F04C0, D_801F04C8);
                s16 x = scale * sinf(pair_angle);
                s16 y = scale * func_00020bf0(pair_angle);
                D_80197178[index].x = x;
                D_80197178[index + 1].x = x;
                D_80197178[index].y = y;
                D_80197178[index + 1].y = y;
                if (panel->angle < 0) {
                    pair_angle = (double)clamp_angle - SLICE_ANGLE(slice, D_801F04C0, D_801F04C8);
                    y = scale * func_00020bf0(pair_angle);
                    if (D_80197178[index].y < y) {
                        D_80197178[index].y = y;
                        D_80197178[index + 1].y = y;
                    }
                }
            }
        }
    }
}
