#include "game/descriptor_15_tasks.h"

void func_001E0720(void)
{
    Descriptor15Task *task;
    s32 index;

    D_801BA5DA = 3;
    D_801B94BC = resource_alloc(3 * sizeof(Descriptor15Task));
    D_801BA6E4 = D_801B94BC;
    for (index = 0; index < D_801BA5DA; index++) {
        D_801BA6E4[index].callback = 0;
    }
    task = D_801BA6E4;
    for (index = 1; index < D_801BA5DA; index++) {
        task->next = index;
        task++;
    }
    task->next = 0xFFFF;
}
