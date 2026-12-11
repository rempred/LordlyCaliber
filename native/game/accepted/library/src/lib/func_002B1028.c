#include "common/types.h"
#include "game/cutscene_scene.h"
#include "game/resource_dispatcher.h"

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

void *resource_free(void *);

extern void *resource_alloc(u32 bytes);
extern void *resource_dma_read(void *buffer, u32 key);
extern u32 resource_read_header_size(u32 key);
extern void *resource_load_decompressed(u32 key);
extern s32 func_002B118C(void);

static __inline__ s32 *read_animation(s32 resource)
{
    u32 *directory;
    s32 *data;
    directory = resource_dma_read(0, 0x019A63EC);
    if (resource_read_header_size(directory[resource]) == 0) {
        return 0;
    } else {
        data = resource_load_decompressed(directory[resource]);
        resource_free(directory);
    }
    return data;
}

s32 func_002B1028(s32 resource, s32 sequence, s32 duration)
{
    SceneAnimation *animation;
    s32 *data;
    s32 index;

    if (g_cutscene_scene_manager->field_1B38[30]) {
        resource_free(((SceneAnimation *)g_cutscene_scene_manager->field_1B38[30])->allocation);
        resource_free(g_cutscene_scene_manager->field_1B38[30]);
    }
    animation = g_cutscene_scene_manager->field_1B38[30] = resource_alloc(sizeof(*animation));
    data = read_animation(resource);
    animation->allocation = data;
    {
        s32 frame_count = *data;
        data += 2;
        animation->frames = (SceneKeyframe *)data;
        data += frame_count * (sizeof(SceneKeyframe) / sizeof(*data));
    }
    index = 0;
    while (1) {
        if (index == sequence) break;
        index += *data++ == -1;
    }
    for (index = 0; index < 20; index++) {
        animation->sequence.values.frame_ids[index] = *data++;
        if (*data == -1) break;
        ((s32 *)((u8 *)animation + 8))[index] = duration;
        data++;
    }
    animation->last = index;
    animation->index = 0;
    func_002B118C();
    return 0;
}
