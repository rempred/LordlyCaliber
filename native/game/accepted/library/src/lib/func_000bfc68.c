#include "game/army_org_motion.h"

float func_00020bf0(float angle);
float sinf(float angle);
float __builtin_sqrtf(float value);
extern const double D_801EFBB8;
extern const double D_801EFBC0;

void func_000bfc68(ArmyOrgMotion *motion, float degrees, float velocity)
{
    float angle = degrees * D_801EFBB8 / D_801EFBC0;
    float drag = 0.0068f;
    float gravity = 9.8f;
    float magnitude;
    float ax, ay;
    float vx;

    motion->vx = velocity * func_00020bf0(angle);
    motion->vy = velocity * sinf(angle);
    magnitude = __builtin_sqrtf(motion->vx * motion->vx + motion->vy * motion->vy);
    vx = motion->vx;
    motion->speed = magnitude;
    ax = magnitude * -drag * vx;
    ay = -gravity - magnitude * drag * motion->vy;
    motion->x = 0;
    motion->y = 0;
    motion->vx = vx + ax * 0.26f;
    motion->vy += ay * 0.26f;
}
