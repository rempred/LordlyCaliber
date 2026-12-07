#include "common/types.h"

typedef float f32;
typedef double f64;

typedef struct {
    u8 reserved_000[0x11C];
    f32 x, height, z;
    u8 reserved_128[0x1D], flags;
} MotionActor;

typedef struct {
    f32 delta_x, field_04, delta_z;
    s16 steps;
    s8 flags;
    u8 reserved_0F;
} ActorMotion;

extern u8 *D_8022A974;
extern u8 D_8018FC19;
extern const f64 D_80239318;
extern const f64 D_80239320;
extern const f64 D_80239328;

void *func_00070F30(u32 bytes);
f32 func_001BC35C(s16 x, s16 y);

void func_002A0B14(s32 slot, f32 start_x, f32 start_z, f32 target_x,
                   f32 target_z, s32 duration, s32 scaled_duration)
{
    f32 distance_squared;
    f32 current_x;
    f32 current_z;
    f32 distance;
    f32 duration_float;
    s32 step_count;
    s32 slot_offset;
    s32 scene_state;
    s32 x_is_default;
    s32 z_is_default;
    MotionActor *actor;
    ActorMotion *motion;
    s16 reached;

    actor = *(MotionActor **)(D_8022A974 + slot * 4 + 0x18);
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
        f64 current_double;
        f64 target_double;
        f64 tolerance;

        reached = 0;
        current_double = (f64)current_x;
        target_double = (f64)target_x;
        tolerance = D_80239318;
        if (current_double < target_double + tolerance &&
            target_double - tolerance < current_double) {
            /* Keep the coordinate store ahead of the reached flag in KMC. */
            do {
                actor->x = target_x;
            } while (0);
            reached = 1;
            tolerance = D_80239320;
        }
        target_double = (f64)target_z;
        current_double = (f64)current_z;
        if (current_double < target_double + tolerance &&
            target_double - tolerance < current_double) {
            actor->z = target_z;
            reached += 2;
        }
    }

    slot_offset = slot * 4;
    if ((s16)reached == 3) {
        return;
    }
    motion = *(ActorMotion **)(slot_offset + (u32)D_8022A974 + 0xF8);
    if (motion == 0) {
        motion = func_00070F30(0x10);
        *(ActorMotion **)(slot_offset + (u32)D_8022A974 + 0xF8) = motion;
    }

    if (scaled_duration != 0) {
        distance_squared = (target_x - current_x) * (target_x - current_x)
                         + (target_z - current_z) * (target_z - current_z);
        if (distance_squared != 0.0f) {
            distance = __builtin_sqrtf(distance_squared);

            distance_squared = (f32)((D_80239328 / (f64)scaled_duration)
                                   * (f64)distance);
            step_count = (s32)distance_squared;
            motion->steps = (s16)step_count;
            motion->delta_x = (target_x - current_x) / (f32)(s16)step_count;
            motion->delta_z = (target_z - current_z) / (f32)(s16)step_count;
        } else {
            motion->delta_x = 0.0f;
            motion->delta_z = 0.0f;
            motion->steps = 1;
            return;
        }
    } else {
        duration_float = (f32)duration;
        motion->steps = (s16)duration;
        motion->delta_x = (target_x - current_x) / duration_float;
        motion->delta_z = (target_z - current_z) / duration_float;
    }
    motion->flags = 0;
}
