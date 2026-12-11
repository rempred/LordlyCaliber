#ifndef OB64_GAME_LOADER_ACTOR_POINT_SLOPE_H
#define OB64_GAME_LOADER_ACTOR_POINT_SLOPE_H

#include "game/loader_scene.h"
#include "common/types.h"

extern float __builtin_sqrtf(float);
extern float __builtin_fabsf(float);
s32 func_00011170(float value);

static inline float point_slope(u8 *actor, float *point)
{
    struct BodyActor *body = (struct BodyActor *)actor;
    float slope = 6.0f;
    float dx, dz, actor_x, point_x;
    s32 source_height, goal_height;

    if (point[1] <= 0.0f) {
        slope = 0.0f;
    } else {
        /* KMC reuses this local for the X difference after the height calls. */
        dx = body->y;
        source_height = func_00011170(dx);
        goal_height = func_00011170(point[1]);
        if (source_height != goal_height) {
            actor_x = body->x;
            point_x = point[0];
            dx = actor_x - point_x;
            dz = body->z - point[2];
            slope = __builtin_sqrtf(dx * dx + dz * dz) / (point[1] - body->y);
        }
    }
    slope = __builtin_fabsf(slope);
    if (slope > 5.0f) {
        slope = 5.0f;
    }
    return slope;
}

#endif
