#include "common/types.h"

typedef struct {
    u8 reserved_000[0x11C];
    float x;
    float height;
    float z;
    u8 reserved_128[0x1D];
    u8 flags;
} MotionActor;

typedef struct {
    float delta_x;
    float field_04;
    float delta_z;
    s16 steps;
    s8 flags;
    u8 reserved_0F;
} ActorMotion;

typedef struct {
    u8 reserved_000[0x18];
    MotionActor *actors[56];
    ActorMotion *motions[56];
} CutsceneSceneManager;

extern CutsceneSceneManager *g_cutscene_scene_manager;
extern u8 D_8018FC19;
extern const double D_80239318;
extern const double D_80239320;
extern const double D_80239328;

extern void *resource_alloc(u32 requested);
extern float func_001BC35C(s16 x, s16 y);

void cutscene_start_actor_motion(s32 slot, float start_x, float start_z, float target_x,
                                 float target_z, s32 duration, s32 scaled_duration)
{
    float distance_squared;
    float current_x;
    float current_z;
    float distance;
    float duration_float;
    s32 step_count;
    s32 scene_state;
    s32 x_is_default;
    s32 z_is_default;
    MotionActor *actor;
    ActorMotion *motion;
    s16 reached;

    actor = g_cutscene_scene_manager->actors[slot];
    if (actor == 0) {
        return;
    }
    x_is_default = start_x == -1.0f;
    z_is_default = start_z == -1.0f;
    if (x_is_default & z_is_default) {
        current_x = actor->x;
        current_z = actor->z;
    } else {
        current_x = start_x;
        current_z = start_z;
        actor->x = current_x;
        actor->z = current_z;
    }

    if (duration == 1) {
        scene_state = D_8018FC19;
        actor->x = target_x;
        actor->z = target_z;
        if (scene_state != 2) {
            return;
        }
        if ((actor->flags & 1) == 0) {
            return;
        }
        actor->height = func_001BC35C(
            (s16)(s32)actor->x,
            (s16)(s32)target_z);
        return;
    }

    {
        double current_double;
        double target_double;
        double tolerance;

        reached = 0;
        current_double = (double)current_x;
        target_double = (double)target_x;
        tolerance = D_80239318;
        if (current_double < target_double + tolerance &&
            target_double - tolerance < current_double) {
            /* KMC schedules the tolerance load ahead of the store without a loop barrier. */
            do {
                actor->x = target_x;
            } while (0);
            reached = 1;
            tolerance = D_80239320;
        }
        target_double = (double)target_z;
        current_double = (double)current_z;
        if (current_double < target_double + tolerance &&
            target_double - tolerance < current_double) {
            actor->z = target_z;
            reached += 2;
        }
    }

    if ((s16)reached == 3) {
        return;
    }
    motion = g_cutscene_scene_manager->motions[slot];
    if (motion == 0) {
        motion = resource_alloc(sizeof(ActorMotion));
        g_cutscene_scene_manager->motions[slot] = motion;
    }

    if (scaled_duration != 0) {
        distance_squared = (target_x - current_x) * (target_x - current_x)
                         + (target_z - current_z) * (target_z - current_z);
        if (distance_squared != 0.0f) {
            distance = __builtin_sqrtf(distance_squared);

            distance_squared = (float)((D_80239328 / (double)scaled_duration)
                                     * (double)distance);
            step_count = (s32)distance_squared;
            motion->steps = (s16)step_count;
            motion->delta_x = (target_x - current_x) / (float)(s16)step_count;
            motion->delta_z = (target_z - current_z) / (float)(s16)step_count;
        } else {
            motion->delta_x = 0.0f;
            motion->delta_z = 0.0f;
            motion->steps = 1;
            return;
        }
    } else {
        duration_float = (float)duration;
        motion->steps = (s16)duration;
        motion->delta_x = (target_x - current_x) / duration_float;
        motion->delta_z = (target_z - current_z) / duration_float;
    }
    motion->flags = 0;
}
