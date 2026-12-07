#include "game/boot_command_stream.h"

extern void *D_801EB288;
extern void *D_801EB28C;
void *func_000016C4(void *);

void func_00132CBC(void)
{
    void **resource = &D_801EB288;

    if (*resource) {
        func_80079618(0x0218E9B4, 0x15, -0x14, 6);
        *resource = 0;
    }
    if (D_801EB28C) {
        func_000016C4(D_801EB28C);
        D_801EB28C = 0;
    }
}
