#include "game/resource_dispatcher.h"
#include "game/resource_dispatcher_types.h"

extern unsigned char *g_cutscene_scene_manager;
#define TRANSFORM (*(DispatchTransform **)(g_cutscene_scene_manager + 0x19F0))
extern unsigned char D_8022A980;
extern const double D_8023EC50;

static inline void set_transform_steps(float x, float y, float sx, float sy, int duration)
{
    DispatchTransform *transform = TRANSFORM;
    transform->duration = duration;
    transform->offset_step_x = (x - transform->offset_x) / duration;
    transform->offset_step_y = (y - transform->offset_y) / duration;
    transform->scale_step_x = (sx - transform->scale_x) / duration;
    transform->scale_step_y = (sy - transform->scale_y) / duration;
}

short func_002AB2A8(short duration)
{
    short frames = 0;
    short scale_frames, offset_frames;
    float scale, scale_x, scale_y;
    DispatchTransform *transform = TRANSFORM;
    D_8022A980 = 0x80;
    if ((double)transform->offset_x == 0.0 && (double)transform->offset_y == 0.0 &&
        (double)transform->scale_x == D_8023EC50 && (double)transform->scale_y == D_8023EC50) {
        D_8022A980 = 0x81;
    }
    if ((D_8022A980 | 1) != D_8022A980) {
        if (duration == 0) {
            /* KMC reuses this float for the squared offset and the larger scale. */
            scale = transform->offset_x * transform->offset_x + transform->offset_y * transform->offset_y;
            offset_frames = (int)(scale / 80.0f);
            frames = offset_frames;
            scale_x = transform->scale_x;
            scale_y = transform->scale_y;
            scale = scale_x > scale_y ? scale_x : scale_y;
            scale -= 1.0f;
            scale_frames = (int)(scale * 100.0f);
            if (frames < scale_frames) {
                frames = scale_frames;
            }
            set_transform_steps(0.0f, 0.0f, 1.0f, 1.0f, frames);
        } else {
            set_transform_steps(0.0f, 0.0f, 1.0f, 1.0f, duration);
        }
    }
    return frames;
}
