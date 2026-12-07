#include "game/loader_2447a0_state.h"
#include "game/loader_2447a0_cache.h"
void *func_000016C4(void *ptr);
void *D_8009DBB8(void *dst, u32 handle);
void bzero(void *p, s32 n);
void D_801C1D90(void);
void D_801C1A94(void);
void D_801C2310(void);
inline void func_0024782C(s32 arg) {
    u32 *idx;
    D_801C1D90();
    D_801C1A94();
    D_801C2310();
    bzero(&D_801D7D60, sizeof(D_801D7D60));
    bzero(&D_801D7EE0, 0x8F4);
    D_801D7EE0.top = 0;
    D_801D7EE0.bottom = 0xF0;
    D_801D7EE0.sequence = arg;
    idx = D_8009DBB8(((void *)0), 0x377870);
    D_801D7EE0.script = D_8009DBB8(((void *)0), idx[0]);
    func_000016C4(idx);
}
