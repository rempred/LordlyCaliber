#include "game/army_org_motion.h"

struct PreviewStatMultipliers {
    float values[3];
};

extern struct PreviewStatMultipliers data_000dc600[];
float __builtin_sqrtf(float value);

/* The final double in the preview data scales the vertical displacement. */
static inline double vertical_motion_scale(void)
{
    return *(const double *)((const u8 *)data_000dc600 + 0x28);
}

void func_000bfd90(ArmyOrgMotion *motion, s32 *x, s32 *y)
{
    float step;
    float speed;
    float x_step;
    float drag;
    float horizontal_drag;
    float velocity_y;
    float y_acceleration;
    float vx_squared;

    step = 0.3f;
    speed = motion->speed;
    x_step = motion->vx * step;
    drag = 0.0068f;
    horizontal_drag = speed * -drag;
    velocity_y = motion->vy;
    motion->y -= (velocity_y * step) * vertical_motion_scale();
    motion->vx = motion->vx + horizontal_drag * motion->vx * step;
    y_acceleration = -9.8f - (drag * speed) * motion->vy;
    motion->x -= x_step;
    vx_squared = motion->vx * motion->vx;
    motion->vy = motion->vy + y_acceleration * step;
    motion->speed = __builtin_sqrtf(vx_squared + motion->vy * motion->vy);
    *x = (s32)motion->x;
    *y = (s32)motion->y;
}
