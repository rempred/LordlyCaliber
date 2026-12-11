#include "common/types.h"

typedef struct {
    u8 pad00[4], level, pad05[0xb];
    float angle, speed;
} MapZoom;
typedef struct {
    float scale, pad04[5], x, y, pad20, center_x, center_y;
} MapCamera;
extern MapZoom *D_801AB850;
extern MapCamera *D_8018F58C;
extern s32 D_801F0DE0, D_801F3610;
extern s8 D_801F0E13;
extern u16 *D_801F0CA0, D_800E8100;
extern u8 D_801F0D90;
extern float D_801F0D94;
extern float D_801E91C8[], D_8018F578, D_8018F580, D_8018F584, D_8018F588;
extern float func_00020bf0(float), sinf(float);

void func_00113694(void)
{
    s32 state = D_801F0DE0;
    float target, radians, radius, horizontal_radius;
    MapCamera *camera;

    if (((state != 42) & (state != 0)) && ((state != 1) & (state != 31)))
        return;
    if (state == 1 && D_801F0E13 == 1)
        return;
    if (state != 31) {
        if ((D_800E8100 & D_801F0CA0[12]) && D_801AB850->level < 2)
            ++D_801AB850->level;
        if ((D_800E8100 & D_801F0CA0[13]) && D_801AB850->level != 0)
            --D_801AB850->level;
    }
    D_801F0D90 = D_801AB850->level;
    /* KMC barrier: preserves level store scheduling ahead of angle load. */
    do {} while (0);
    D_801F0D94 = D_801AB850->angle;
    switch (D_801AB850->level) {
    case 1:
        target = (D_801E91C8[0] + D_801E91C8[1]) * 0.6f;
        break;
    case 2:
        target = D_801E91C8[1];
        break;
    case 0:
    default:
        target = D_801E91C8[0];
        break;
    }
    if (D_801AB850->angle < target) {
        D_801F3610 = 1;
        D_801AB850->speed += 0.18f;
        if (D_801AB850->speed > 2.5f) D_801AB850->speed = 2.5f;
        D_801AB850->angle += D_801AB850->speed;
        if (D_801AB850->angle > target) {
            D_801AB850->angle = target;
            D_801AB850->speed = 0;
        }
    } else if (D_801AB850->angle > target) {
        D_801F3610 = 1;
        D_801AB850->speed -= 0.18f;
        if (D_801AB850->speed < -2.5f) D_801AB850->speed = -2.5f;
        D_801AB850->angle += D_801AB850->speed;
        if (D_801AB850->angle < target) {
            D_801AB850->angle = target;
            D_801AB850->speed = 0;
        }
    }
    if (D_801AB850->angle < D_801E91C8[0]) {
        D_801AB850->angle = D_801E91C8[0];
        D_801AB850->speed = 0;
    }
    if (D_801AB850->angle > D_801E91C8[1]) {
        D_801AB850->angle = D_801E91C8[1];
        D_801AB850->speed = 0;
    }
    D_801F0D94 = D_801AB850->angle;
    camera = D_8018F58C;
    {
        /* KMC retains the separate angle and lower-bound reads in this order. */
        float angle = *(volatile float *)&D_801AB850->angle;
        float lower = *(volatile float *)&D_801E91C8[0];
        camera->scale = D_8018F584 + (D_8018F588 - D_8018F584) *
            (angle - lower) / (D_801E91C8[1] - lower);
    }
    radians = D_801AB850->angle / 360.0f * 6.2831855f;
    {
        float cosine = func_00020bf0(radians);
        radius = D_8018F578;
        horizontal_radius = radius * D_8018F580;
        camera->y = camera->center_y + radius * cosine;
    }
    camera = D_8018F58C;
    camera->x = camera->center_x + horizontal_radius * sinf(radians);
}
