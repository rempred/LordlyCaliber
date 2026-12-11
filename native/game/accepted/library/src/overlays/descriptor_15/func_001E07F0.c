#include "game/descriptor_15_tasks.h"

void func_001E07F0(void)
{
    Descriptor15Task *task = D_801BA6E4;
    s32 index;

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
}
