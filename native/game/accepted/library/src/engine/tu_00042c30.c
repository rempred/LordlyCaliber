#include "common/types.h"

#define MODE_BYTE_80187020 (*(u8 *)0x80187020)

extern u8 D_80187021;
extern u8 g_high_res_mode;

unsigned char func_00042c30(void)
{
    return MODE_BYTE_80187020;
}

u8 func_00042c3c(void)
{
    u8 pending_mode = D_80187021;
    D_80187021 = 0;
    return pending_mode;
}

void func_00042c50(signed char value)
{
    MODE_BYTE_80187020 = (u8)value;
}

void func_00042c5c(int value)
{
    u8 selected = value;
    if (g_high_res_mode != selected) {
        D_80187021 = (unsigned int)value + 1;
    }
    g_high_res_mode = selected;
}
