#include "game/ovl09_draw.h"
#include "game/ovl16_rectangle.h"

extern int __builtin_abs(int value);

void func_0015F260(s32 x, s32 y, u32 value, s32 digits)
{
    s32 skipLeading = 0;
    s32 magnitude;
    s32 number = (s32)value;
    s32 digitX;
    s32 column;
    magnitude = __builtin_abs(number);
    if (digits == 0) {
        if (magnitude < 10) {
            digits = 1;
        } else {
            digits = magnitude < 100 ? 2 : 3;
        }
    } else if (digits < 0) {
        digits = -digits;
        skipLeading = 1;
    }
    number = magnitude;
    digitX = x + (digits - 1) * 7;
    for (column = 0; column < digits; column++) {
        s32 digit = number % 10;
        if (((skipLeading != 0) & (number == 0)) && column != 0) {
            goto advance_column;
        }
        OVL16_GFX(0xE7000000, 0);
        OVL16_RECT(digitX, y, digitX + 7, y + 9, digit * 7 * 32, 0, 1024, 1024);
        OVL16_GFX(0xE7000000, 0);
advance_column:
        number /= 10;
        digitX -= 7;
    }
    OVL16_GFX(0xE7000000, 0);
}
