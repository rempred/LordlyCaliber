/*
 * Release the mission number images and three title resources.
 * The five image slots correspond to the loads in func_002893E4.
 */
#include "game/chapter_card.h"

extern void *resource_free(void *buffer);

void func_00289504(void)
{
    resource_free((u8 *)D_8023DE14);
    resource_free((u8 *)D_8023DE10);
    resource_free((u8 *)D_8023E594);
    resource_free((u8 *)D_8023E598);
    resource_free((u8 *)D_8023E59C);
}
