#include "game/cold_boot_task.h"
extern u16 D_801F0534;
extern Task23 *D_801F0560;
void func_0023B5FC(Task23 *t) {
    t->fn = ((void *)0);
    t->hE = 0;
    t->next = D_801F0534;
    D_801F0534 = t - D_801F0560;
}
