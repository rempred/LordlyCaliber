#include "game/ovl08_resource_slots.h"

void bzero(void *p, s32 size);
void *func_00001330(unsigned int size);
void func_00145B40(void) {
    s32 i;
    D_801FDA00 = 0x20;
    D_801FDA54 = func_00001330(0x280);
    bzero(D_801FDA54, 0x280);
    for (i = 0; i < D_801FDA00 - 1; i++) {
        D_801FDA54[i].kind = 0;
        D_801FDA54[i].next = i + 1;
    }
    D_801FDA54[i].kind = 0;
    D_801FDA54[i].next = 0xFF;
    D_801FDA02 = 0;
}
