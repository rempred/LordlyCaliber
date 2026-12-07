#include "common/types.h"

extern u8 *D_8022A974;
void *resource_alloc(u32 bytes);
void *func_0002e138(u32 key);

void func_002A5370(u8 alternate)
{
    void **resources;
    *(void ***)(D_8022A974 + 0x14) = resource_alloc(3 * sizeof(void *));
    resources = *(void ***)(D_8022A974 + 0x14);
    if (!alternate)
        resources[0] = func_0002e138(0x01DEE82C);
    else
        resources[0] = func_0002e138(0x01DF7BF8);
    resources[2] = func_0002e138(0x01DC873E);
    resources[1] = func_0002e138(0x01DCB92C);
}
