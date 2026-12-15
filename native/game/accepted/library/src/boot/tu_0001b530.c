#include "common/types.h"
#include "game/nu_si_message.h"

extern NUCallBackList *D_800A9EA0;

u32 cpu_set_int_mask(u32 mask);

void func_0001b530(NUCallBackList *list) {
    NUCallBackList **link;
    s32 callbackCount;
    u32 mask;
    link = &D_800A9EA0;
    while (*link) {
        if ((*link)->majorNo == list->majorNo) {
            return;
        }
        link = &(*link)->next;
    }
    for (callbackCount = 1; list->func[callbackCount] != 0; callbackCount++) {
    }
    mask = cpu_set_int_mask(1);
    *link = list;
    list->next = 0;
    list->funcNum = callbackCount;
    cpu_set_int_mask(mask);
}

void func_0001b5d0(NUCallBackList *list) {
    NUCallBackList **link;
    NUCallBackList *nextList;
    u32 mask;
    link = &D_800A9EA0;
    while (*link) {
        nextList = (*link)->next;
        if (nextList == list) {
            mask = cpu_set_int_mask(1);
            (*link)->next = nextList->next;
            nextList->next = 0;
            cpu_set_int_mask(mask);
            break;
        }
        link = &(*link)->next;
    }
}
