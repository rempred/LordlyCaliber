/*
 * Release the mission card background images and duplicated pixel buffer.
 * Clear all three shared pointers after freeing the resources.
 */
#include "game/chapter_card.h"

extern void *resource_free(void *buffer);

void func_002879F8(void)
{
    resource_free((u8 *)D_8023E580);
    resource_free((u8 *)D_8023E588);
    resource_free(D_8023E584);

    D_8023E580 = 0;
    D_8023E588 = 0;
    D_8023E584 = 0;
}
