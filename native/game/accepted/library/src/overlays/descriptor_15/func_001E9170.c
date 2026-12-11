#include "game/descriptor_15_image_slots.h"

void *resource_alloc(u32 bytes);

void func_001E9170(void)
{
    s32 index;

    for (index = 0; index < 5; index++) {
        D_801BA5E0[index] = resource_alloc(0x25808);
    }
}
