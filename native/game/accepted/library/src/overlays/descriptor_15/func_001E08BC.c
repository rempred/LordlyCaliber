#include "game/descriptor_15_tasks.h"

Descriptor15Task *func_001E08BC(Descriptor15TaskCallback callback)
{
    return start_task(callback);
}

static void func_001E0938(Descriptor15Task *task)
{
    task->callback = 0;
    task->waiting = 0;
    task->next = D_801BA5D8;
    D_801BA5D8 = task - D_801BA6E4;
}

static void func_001E0994(Descriptor15Task *task, u16 resume_state)
{
    task->delay = -1;
    task->resume_state = resume_state;
    task->state = 0;
    task->waiting = 1;
}

static void func_001E09B0(Descriptor15Task *task)
{
    task->delay = 0;
    task->waiting = 0;
}

typedef struct {
    s16 *values;
    u16 key;
} Descriptor15KeyList;

static s16 func_001E09BC(Descriptor15KeyList *list)
{
    s16 index;

    if (list == 0 || list->values == 0) {
        return 0;
    }
    for (index = 0; list->values[index] != 0; index++) {
        if (list->values[index] == list->key) {
            return list->key;
        }
    }
    return 0;
}
