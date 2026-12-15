/*
 * Schedule effect tasks and their children in a linked list.
 * Dispatch messages, resume tasks after countdowns
 * or animation waits, and recycle completed E03Task records.
 */
#include "game/effect_runtime_e03_internal.h"

s32 D_80220D80;
E03Task *D_80220D88;
E03Task *D_80220D8C;
s32 D_80220D90;
u16 D_80220E8E;
void *D_80220EDC;

void func_00262450(void)
{
    s32 index;

    D_80220D80 = 24;
    D_80220E8E = 0;
    D_80220D8C = 0;
    D_80220D88 = 0;
    D_80220FE8 = 0;
    D_80220D90 = 24;
    D_80220EDC = resource_alloc(0xF04);
    D_80220D84 = D_80220EDC;
    D_80220D94 = (E03Task **)&D_80220D84[D_80220D80];
    D_80220D94[D_80220D90] = 0;
    for (index = 0; index < D_80220D80; index++) {
        D_80220D84[index].callback_04 = 0;
    }
    for (index = 0; index < D_80220D80 - 1; index++) {
        D_80220D84[index].next_free_00 = index + 1;
    }
    D_80220D84[index].next_free_00 = 0xFFFF;
}

void func_00262588(void)
{
    resource_free(D_80220EDC);
}

void func_002625AC(void)
{
    E03Task *task;

    task = D_80220D88;
    D_80220FE8 = 0;
    while (task != 0) {
        if (task->state_08 >= 0x100) {
            func_0026285C(task, task->state_08);
        } else {
            switch (task->state_08) {
            case 1:
                if (task->countdown_1A != -1) {
                    task->countdown_1A--;
                    if (task->countdown_1A <= 0) {
                        task->state_08 = task->resume_state_18;
                    }
                }
                break;
            case 2:
                if (task->field_1C->field_10 >= task->field_20) {
                    task->state_08 = task->resume_state_18;
                }
                break;
            }
        }
        task = task->next_10;
    }
    D_80220FE8 = 0;
}

void *func_00262694(void)
{
    E03Task *task;

    if (D_80220E8E != 0xFFFF) {
        task = &D_80220D84[D_80220E8E];
        D_80220E8E = task->next_free_00;
    } else {
        for (;;) {
        }
    }
    return task;
}

void func_002626E4(void *taskView)
{
    E03Task *task = taskView;
    task->callback_04 = 0;
    task->field_14 = 0;
    task->next_10 = 0;
    task->previous_0C = 0;
    task->state_08 = 0;
    task->next_free_00 = D_80220E8E;
    D_80220E8E = task - D_80220D84;
}

void func_00262730(E03Task *after, E03Task *task)
{
    if (after == 0) {
        if (D_80220D8C != 0) {
            /* The for update retains KMC global-reload scheduling. */
            for (; D_80220D8C->next_10 != 0;
                 D_80220D8C = D_80220D8C->next_10) {
            }
            D_80220D8C->next_10 = task;
        }
        task->previous_0C = D_80220D8C;
        D_80220D8C = task;
        if (D_80220D88 == 0) {
            D_80220D88 = task;
        }
    } else {
        task->next_10 = after->next_10;
        after->next_10 = task;
        if (task->next_10 != 0) {
            task->next_10->previous_0C = task;
        }
        task->previous_0C = after;
        task->field_14 = after;
        if (task->next_10 == 0) {
            D_80220D8C = task;
        }
    }
}

void func_002627E0(E03Task *task)
{
    E03Task *next;
    E03Task *previous;

    next = task->next_10;
    previous = task->previous_0C;
    if (next != 0) {
        next->previous_0C = previous;
    }
    if (previous != 0) {
        previous->next_10 = next;
    }
    if (D_80220D88 == task) {
        D_80220D88 = next;
    }
    if (D_80220D8C == task) {
        D_80220D8C = previous;
    }
}

void func_00262830(short value)
{
    E03Task *task = D_80220FE8;

    task->state_08 = value;
}

void func_00262840(void *taskView)
{
    E03Task *task = taskView;

    task->state_08 = 0x100;
    task->callback_04 = 0;
    task->field_14 = 0;
    task->next_10 = 0;
    task->previous_0C = 0;
}

s32 func_0026285C(void *taskView, u16 command)
{
    E03Task *task = taskView;
    s32 result;

    D_80220FE8 = task;
    D_80220D94[--D_80220D90] = task;
    result = task->callback_04(command, task->payload_24);
    D_80220FE8 = D_80220D94[++D_80220D90];
    return result;
}

void func_002628E4(int value)
{
    E03Task *task = D_80220FE8;

    task->callback_04(value & 0xFFFF, task->payload_24);
}

/* Keep acquisition inline to retain KMC returned-pointer lifetimes. */
static inline E03Task *e03AllocateTask(void)
{
    E03Task *task;

    if (D_80220E8E != 0xFFFF) {
        task = &D_80220D84[D_80220E8E];
        D_80220E8E = task->next_free_00;
    } else {
        for (;;) {
        }
    }
    return task;
}

void *func_00262910(void *callback, void *afterView)
{
    E03Task *after = afterView;
    E03Task *task;

    task = e03AllocateTask();
    if (task != 0) {
        task->state_08 = 0x100;
        task->callback_04 = 0;
        task->field_14 = 0;
        task->next_10 = 0;
        task->previous_0C = 0;
        if (after == 0) {
            if (D_80220D8C != 0) {
                /* Keep the same KMC traversal form as the list helper. */
                for (; D_80220D8C->next_10 != 0;
                     D_80220D8C = D_80220D8C->next_10) {
                }
                D_80220D8C->next_10 = task;
            }
            task->previous_0C = D_80220D8C;
            D_80220D8C = task;
            if (D_80220D88 == 0) {
                D_80220D88 = task;
            }
        } else {
            task->next_10 = after->next_10;
            after->next_10 = task;
            if (task->next_10 != 0) {
                task->next_10->previous_0C = task;
            }
            task->previous_0C = after;
            task->field_14 = after;
            if (task->next_10 == 0) {
                D_80220D8C = task;
            }
        }
        task->callback_04 = (E03TaskCallback)callback;
        D_80220D94[--D_80220D90] = task;
        D_80220FE8 = task;
        task->callback_04(0x100, task->payload_24);
        D_80220FE8 = D_80220D94[++D_80220D90];
    }
    return task;
}

void *func_00262AB0(void *callback)
{
    return func_00262910(callback, D_80220FE8);
}

void func_00262AD4(E03Task *task)
{
    E03Task *next;
    E03Task *previous;

    next = task->next_10;
    previous = task->previous_0C;
    if (next != 0) {
        next->previous_0C = previous;
    }
    if (previous != 0) {
        previous->next_10 = next;
    }
    if (D_80220D88 == task) {
        D_80220D88 = next;
    }
    if (D_80220D8C == task) {
        D_80220D8C = previous;
    }
    task->callback_04 = 0;
    task->field_14 = 0;
    task->next_10 = 0;
    task->previous_0C = 0;
    task->state_08 = 0;
    task->next_free_00 = D_80220E8E;
    D_80220E8E = task - D_80220D84;
}

void func_00262B68(void)
{
    E03Task *task;
    E03Task *next;
    E03Task *previous;

    task = D_80220FE8;
    next = task->next_10;
    previous = task->previous_0C;
    if (next != 0) {
        next->previous_0C = previous;
    }
    if (previous != 0) {
        previous->next_10 = next;
    }
    if (D_80220D88 == task) {
        D_80220D88 = next;
    }
    if (D_80220D8C == task) {
        D_80220D8C = previous;
    }
    task->callback_04 = 0;
    task->field_14 = 0;
    task->next_10 = 0;
    task->previous_0C = 0;
    task->state_08 = 0;
    task->next_free_00 = D_80220E8E;
    D_80220E8E = task - D_80220D84;
}

void *func_00262C04(void *parentView, void *callback)
{
    E03Task *parent = parentView;
    E03Task *task;
    E03Task *result;

    task = parent->next_10;
    result = 0;
    while (task != 0) {
        if (task->field_14 != parent) {
            break;
        }
        if (task->callback_04 == (E03TaskCallback)callback) {
            result = task;
            break;
        }
        task = task->next_10;
    }
    return result;
}

short func_00262C44(void)
{
    E03Task *task = D_80220FE8;

    return task->countdown_1A;
}

void func_00262C54(short value)
{
    E03Task *task = D_80220FE8;

    task->countdown_1A = value;
}

void func_00262C64(signed short count, signed short command)
{
    E03Task *task = D_80220FE8;

    task->countdown_1A = count;
    task->resume_state_18 = command;
    task->state_08 = 1;
}

void func_00262C80(void)
{
    D_80220FE8->field_14->countdown_1A = 0;
}

void func_00262C94(void *recordView, s32 value, s32 resume_state)
{
    E03Pool94 *record = recordView;
    E03Task *task;

    task = D_80220FE8;
    task->resume_state_18 = resume_state;
    task->field_1C = record;
    task->field_20 = value;
    task->state_08 = 2;
}
