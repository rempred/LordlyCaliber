/*
 * Map a battle actor selector to the priority used to separate nearby
 * child sprites. Equal priorities split the spacing adjustment.
 */
#include "common/types.h"

s32 func_0021B3E8(s32 selector)
{
    switch (selector) {
    case 0x2:
    case 0x8:
        return 0xA;
    case 0x3C:
        return 0;
    case 0x1:
        return 1;
    case 0x6:
    case 0x7:
    case 0xC:
    case 0xE:
    case 0x13:
    case 0x21:
    case 0x2D:
    case 0x30:
    case 0x32:
        return 0x14;
    default:
        return 5;
    }
}
