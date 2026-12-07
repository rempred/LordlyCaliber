#include "common/types.h"
#include "common/bcopy.h"

extern void *D_800C4BB8;
void *resource_alloc(u32 bytes);

void *func_0007dca0(void)
{
    void *copy = resource_alloc(0x25800);

    bcopy(D_800C4BB8, copy, 0x25800);
    return copy;
}
