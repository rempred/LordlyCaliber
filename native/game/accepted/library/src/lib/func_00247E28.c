#include "game/loader_2447a0_state.h"
#include "game/loader_2447a0_cache.h"
void *func_000016C4(void *ptr);
void bzero(void *p, s32 n);
void func_00247E28(void);
extern Loader244Counter *D_801D87D0;
extern void *D_801D7EE8;
void D_801C234C(void);
void D_801C1A9C(void);
void D_801C1D98(void);
void func_00247E28(void) {
    u32 i;
    s32 j;
    for (i = 0; i < 20; i++) {
        Loader244Slot *s = &D_801D7EFC[i];
        if (s->type == 0) {
        } else if (s->type < 3) {
        } else if (s->type == 3) {
            func_000016C4(*(void **)s->data1C);
        }
        func_000016C4(s->positions);
        bzero(s, 0x60);
    }
    for (i = 0; i < 20; i++) {
        bzero(&D_801D867C[i], 0x10);
    }
    func_000016C4(D_801D87D0);
    func_000016C4(D_801D7EE8);
    for (j = 0; j < 32; j++) {
        func_000016C4(D_801D7D60.images[j]);
    }
    bzero(&D_801D7D60, sizeof(D_801D7D60));
    D_801C234C();
    D_801C1A9C();
    D_801C1D98();
    bzero(&D_801D7EE0, 0x8F4);
}
