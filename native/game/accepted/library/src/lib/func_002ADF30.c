#include "game/resource_dispatcher.h"
extern unsigned char *D_801CE8BC;
extern void *resource_free(void *);
extern void func_00201D24(void);
extern void func_001FF108(void);
extern void func_002091F4(void);
extern void func_001F34B0(void);
extern void func_00205228(void);
extern void func_00204F2C(void);
extern void func_002057DC(void);

void func_002ADF30(void)
{
    if (D_801CE8BC != 0) {
        func_00201D24();
        func_001FF108();
        func_002091F4();
        func_001F34B0();
        func_00205228();
        func_00204F2C();
        func_002057DC();
        resource_free(D_801CE8BC);
        D_801CE8BC = 0;
    }
}
