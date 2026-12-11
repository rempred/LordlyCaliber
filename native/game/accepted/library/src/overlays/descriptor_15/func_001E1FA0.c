#include "game/descriptor_15_tasks.h"

typedef struct {
    s16 index;
    u8 pad02[2];
    s32 delay;
    s16 first, second;
} Descriptor15Fade;

extern u16 D_801B94A8[];

s32 func_001E1FA0(u16 state, Descriptor15Task *task)
{
    s32 event;
    Descriptor15TaskScene *scene;
    Descriptor15Interpolation *fade_control;
    Descriptor15Fade *fade = (Descriptor15Fade *)((u8 *)task + 0x18);

    event = state;
    scene = D_801B94B8;
    fade_control = &scene->interpolation;
    if (event == 0x100) {
        goto start_fade;
    }
    if (event < 0x101) {
        if (event == 0x10) {
            goto start_task;
        }
        if (event == 0x11) {
            goto release_task;
        }
    } else {
        if (event == 0x102) {
            goto finish_fade;
        }
        if (event < 0x102) {
            goto advance_fade;
        }
    }
    return 0;

release_task:
    task->callback = 0;
    task->waiting = 0;
    task->next = D_801BA5D8;
    D_801BA5D8 = task - D_801BA6E4;
    scene->secondary = 0;
    goto done;

start_task:
    fade->index = 0;
    fade->delay = 34;
    fade->first = 0;
    fade->second = 0;
    task->state = 0x100;
    goto done;

start_fade:
    if (--fade->delay <= 0) {
        fade->delay = 0;
        fade_control->value = &fade->first;
        fade_control->target = 155;
        fade_control->frames = 120;
        if (func_001E0A38()) {
            u32 delay = D_801B94A8[fade->index];
            task->state = 0x101;
            fade->delay = delay;
        }
    }
    return 0;

advance_fade:
    if (--fade->delay <= 0) {
        fade->second = 0;
        if (++fade->index == 7) {
            fade->index = 6;
            fade->first = 155;
            fade->second = 255;
            task->state = 0x102;
            goto done;
        }
        fade->delay = D_801B94A8[fade->index];
    }
    fade_control->value = &fade->first;
    fade_control->target = 155;
    fade_control->frames = 120;
    func_001E0A38();
    fade_control->value = &fade->second;
    fade_control->target = 255;
    fade_control->frames = 120;
    func_001E0A38();
    goto done;

finish_fade:
    fade_control->value = &fade->first;
    fade_control->target = 0;
    fade_control->frames = 120;
    if (func_001E0A38()) {
        task->state = 0x11;
    }

done:
    return 0;
}
