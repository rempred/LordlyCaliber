#include "common/types.h"

typedef struct {
    s32 offset_x[20], offset_y[20], x[20], y[20], angle[20], scale[20];
} SceneKeyframe;

typedef struct {
    SceneKeyframe *frames;
    void *allocation;
    s32 durations[19];
    union {
        struct {
            s32 frame_ids[20];
            float offset_step[20][2];
        } values;
        s32 words[60];
    } sequence;
    float position_step[20][2], angle_step[20], scale_step[20];
    s32 remaining, index, last;
} SceneAnimation;

typedef struct {
    s32 matrix[4][4];
    float x, y, offset_x, offset_y, angle, scale;
} SceneTransform;

typedef struct {
    u8 prefix[0x1BB0];
    SceneAnimation *animation;
    u8 fields1BB4[0xA0];
    SceneTransform *transforms[20];
} AnimationScene;
extern AnimationScene *g_cutscene_scene_manager;
void *resource_free(void *);

s32 func_002B118C(void)
{
    SceneAnimation *animation = g_cutscene_scene_manager->animation;
    s32 index = animation->index, last = animation->last;
    SceneKeyframe *current = &animation->frames[animation->sequence.values.frame_ids[index]];
    /* Retail reads one word ahead even at the last keyframe. At index 19
       that word overlaps the first delta. Only a continuing sequence uses
       the computed address as a frame pointer. */
    u32 next_address = (u32)animation->frames +
                       animation->sequence.words[index + 1] * sizeof(SceneKeyframe);
    SceneKeyframe *next;
    s32 i, duration;

    for (i = 0; i < 20; i++) {
        SceneTransform *transform = g_cutscene_scene_manager->transforms[i];
        transform->offset_x = current->offset_x[i] / 1000.0f;
        transform->offset_y = current->offset_y[i] / 1000.0f;
        transform->x = current->x[i] / 1000.0f;
        transform->y = current->y[i] / 1000.0f;
        transform->angle = current->angle[i] / 1000.0f;
        transform->scale = current->scale[i] / 1000.0f;
    }
    if (last == index) {
        resource_free(animation->allocation);
        resource_free(animation);
        g_cutscene_scene_manager->animation = 0;
        return -1;
    }

    next = (SceneKeyframe *)next_address;
    animation->remaining = animation->durations[index];
    duration = animation->remaining;
    for (i = 0; i < 20; i++) {
        animation->sequence.values.offset_step[i][0] = (next->offset_x[i] - current->offset_x[i]) / duration;
        animation->sequence.values.offset_step[i][1] = (next->offset_y[i] - current->offset_y[i]) / duration;
        animation->position_step[i][0] = (next->x[i] - current->x[i]) / duration;
        animation->position_step[i][1] = (next->y[i] - current->y[i]) / duration;
        animation->angle_step[i] = (next->angle[i] - current->angle[i]) / duration;
        animation->scale_step[i] = (next->scale[i] - current->scale[i]) / duration;
    }
    for (i = 0; i < 20; i++) {
        animation->sequence.values.offset_step[i][0] /= 1000.0f;
        animation->sequence.values.offset_step[i][1] /= 1000.0f;
        animation->position_step[i][0] /= 1000.0f;
        animation->position_step[i][1] /= 1000.0f;
        animation->angle_step[i] /= 1000.0f;
        animation->scale_step[i] /= 1000.0f;
    }
    animation->index++;
    return 0;
}
