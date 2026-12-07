#include "game/ovl16_rectangle.h"
#include "game/scenario_loader_draw.h"

extern int __builtin_abs(int value);

void func_00151318(s32 x, s32 y, s32 value, s32 digits)
{
    s32 number = value;
    s32 skipLeading;
    s32 magnitude;
    s32 digitX;
    s32 column;
    skipLeading = 0;
    magnitude = __builtin_abs(number);
    if (digits == 0) {
        if (magnitude < 10) digits = 1;
        else if (magnitude < 100) digits = 2;
        else digits = 3;
        number = magnitude;
    } else if (digits < 0) {
        digits = -digits;
        skipLeading = 1;
        number = magnitude;
    } else {
        number = magnitude;
    }
    digitX = x + (digits - 1) * 7;
    for (column = 0; column < digits; column++) {
        s32 digit = number % 10;
        if (((skipLeading != 0) & (number == 0)) && column != 0) {
            goto advance_column;
        }
        OVL16_GFX(0xE7000000, 0);
        OVL16_RECT(digitX, y, digitX + 6, y + 7, digit * 6 * 32, 0, 1024, 1024);
        OVL16_GFX(0xE7000000, 0);
advance_column:
        number /= 10;
        digitX -= 7;
        if (((number == 0) & (value < 0)) && skipLeading) {
            func_00151F40(digitX, y, 0x6A);
            break;
        }
    }
    if ((value < 0) & (skipLeading == 0))
        func_00151F40(digitX, y, 0x6A);
    OVL16_GFX(0xE7000000, 0);
}
