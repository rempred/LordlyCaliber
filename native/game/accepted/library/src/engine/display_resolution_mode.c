/*
 * Track the display resolution and pending changes to g_high_res_mode.
 * func_00042c5c queues a changed mode and func_00042c3c consumes it.
 */
#include "common/types.h"

extern u8 D_80187021;
extern u8 g_high_res_mode;

unsigned char func_00042c30(void)
{
    return g_high_res_mode;
}

u8 func_00042c3c(void)
{
    u8 pending_mode = D_80187021;
    D_80187021 = 0;
    return pending_mode;
}

void func_00042c50(signed char value)
{
    g_high_res_mode = (u8)value;
}

void func_00042c5c(int value)
{
    u8 selected = value;
    if (g_high_res_mode != selected) {
        D_80187021 = (unsigned int)value + 1;
    }
    g_high_res_mode = selected;
}
