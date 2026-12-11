#include "game/descriptor_15_tasks.h"
#include "game/sound_channel_services.h"

extern SoundChannel g_bgm_sound_channel;

s16 func_001E3104(void)
{
    Descriptor15Task *task;
    s32 index;

    switch (D_801B94B8->state) {
    case 1:
        return -1;
    case 0:
        D_801B94B8->task = 0;
        D_801B94B8->secondary = 0;
        D_801B94B8->state = 2;
        break;
    case 2:
        func_0003fb94(&g_bgm_sound_channel, 16);
        D_801B94B8->task = start_task(func_001E21D4);
        D_801B94B8->state = 4;
        break;
    case 4:
        if (D_801B94B8->task == 0 && D_801B94B8->secondary == 0) {
            D_801B94B8->state = 5;
        }
        break;
    case 5:
        D_801B94B8->state = 1;
        break;
    }
    task = D_801BA6E4;
    for (index = 0; index < D_801BA5DA; index++) {
        if (task->callback != 0) {
            if (task->state >= 0x10) {
                task->callback(task->state, task);
            } else if (task->state == 0 && task->delay != -1) {
                if (--task->delay <= 0) {
                    task->state = task->resume_state;
                }
            }
        }
        task++;
    }
    return 0;
}
