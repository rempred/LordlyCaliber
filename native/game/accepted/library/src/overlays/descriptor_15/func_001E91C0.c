#include "game/descriptor_15_image_slots.h"

void *resource_free(void *allocation);

void func_001E91C0(void)
{
    s32 index;

    for (index = 0; index < 5; index++) {
        resource_free(D_801BA5E0[index]);
    }
}
