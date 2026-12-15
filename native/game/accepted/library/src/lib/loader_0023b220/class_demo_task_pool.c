/*
 * Manage the three Task23 records used by the class demo.
 * Start and recycle callbacks, count down delays and resume paused tasks.
 */
#include "common/bcopy.h"
#include "game/cold_boot_task.h"

extern void *D_801F0530;
u16 D_801F0534;
Task23 *D_801F0560;
s32 D_801F0538;

void *resource_alloc(unsigned int size);
void *resource_free(void *p);

void func_0023B3E0(void)
{
    Task23 *task;
    s32 index;

    D_801F0538 = 3;
    D_801F0534 = 0;
    D_801F0530 = resource_alloc(0x90);
    bzero(D_801F0530, 0x90);
    D_801F0560 = D_801F0530;
    for (index = 0; index < D_801F0538; index++) {
        D_801F0560[index].fn = 0;
    }
    task = D_801F0560;
    for (index = 1; index < D_801F0538; index++) {
        task->next = index;
        task++;
    }
    task->next = 0xFFFF;
}

void func_0023B498(void)
{
    resource_free(D_801F0530);
}

void func_0023B4BC(void)
{
    Task23 *task = D_801F0560;
    s32 index;

    for (index = 0; index < D_801F0538; task++, index++) {
        if (task->fn == 0) {
            continue;
        }
        if (task->state >= 0x10) {
            task->fn(task->state, task);
            continue;
        }
        if (task->state != 0) {
            continue;
        }
        if (task->hC == -1) {
            continue;
        }
        if (--task->hC > 0) {
            continue;
        }
        task->state = task->nextState;
    }
}

Task23 *func_0023B588(Task23Callback fn)
{
    Task23 *task = 0;

    if (D_801F0534 != 0xFFFF) {
        task = &D_801F0560[D_801F0534];
        D_801F0534 = task->next;
    }
    if (task != 0) {
        task->fn = fn;
        task->hE = 0;
        fn(0x10, task);
    }
    return task;
}

void func_0023B5FC(Task23 *task)
{
    task->fn = 0;
    task->hE = 0;
    task->next = D_801F0534;
    D_801F0534 = task - D_801F0560;
}

void func_0023B650(void *object, signed short next_state)
{
    Task23 *task = object;

    task->hC = -1;
    task->nextState = next_state;
    task->state = 0;
    task->hE = 1;
}

void func_0023B66C(Task23 *task)
{
    task->hC = 0;
    task->hE = 0;
}
