#include "game/loader_actor_point_slope.h"
#include "game/cutscene_scene.h"

extern const double D_80239230, D_80239238;
extern float func_0002d3e0(float y, float x);
extern float func_0029EAB0(float angle);

static inline float point_angle(u8 *actor, float *point)
{
    float angle = func_0002d3e0(((struct BodyActor *)actor)->x - point[0],
                                point[2] - ((struct BodyActor *)actor)->z);
    return func_0029EAB0((float)(angle * D_80239230 / D_80239238) + 180.0f);
}

void func_0029D2B4(void)
{
    u32 slot;
    if (*(float *)&g_cutscene_scene_manager->field_0008 != 0.0f) {
        for (slot = 0; slot < 28; slot++) {
            u8 *actor = g_cutscene_scene_manager->actors[slot];
            if (actor) {
                float *point = (float *)&g_cutscene_scene_manager->field_0004;
                float angle = point_angle(actor, point);
                point = (float *)&g_cutscene_scene_manager->field_0004;
                *(float *)(actor + 0x12C) = angle;
                *(float *)(actor + 0x130) = point_slope(actor, point);
            }
        }
    }
}
