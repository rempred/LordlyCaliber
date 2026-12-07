#include "game/cold_boot_task.h"
extern u16 D_801F0534;
extern Task23 *D_801F0560;
Task23 *func_0023B588(Task23Callback fn) {
    Task23 *t = ((void *)0);
    if (D_801F0534 != 0xFFFF) {
        t = &D_801F0560[D_801F0534];
        D_801F0534 = t->next;
    }
    if (t != ((void *)0)) {
        t->fn = fn;
        t->hE = 0;
        fn(0x10, t);
    }
    return t;
}
