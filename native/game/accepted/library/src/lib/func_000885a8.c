#include "game/army_org_draw_calls.h"
#include "game/scenario_panel_rect.h"

extern int __builtin_abs(int number);

void func_000885a8(s32 left, s32 y, s32 value, s32 digits)
{
    s32 suppress = 0;
    s32 magnitude = __builtin_abs(value);
    s32 number, x, column;

    if (digits == 0) {
        if (magnitude < 10) digits = 1;
        else if (magnitude < 100) digits = 2;
        else digits = 3;
    } else if (digits < 0) {
        digits = -digits;
        suppress = 1;
    }
    number = magnitude;
    x = left + (digits - 1) * 7;
    for (column = 0; column < digits; column++) {
        s32 digit = number % 10;
        if (((suppress != 0) & (number == 0)) && column != 0) {
            goto advance_digit;
        }
        PANEL_RECT(x, y, x + 6, y + 7, digit * 6, 0);
advance_digit:
        number /= 10;
        x -= 7;
        if ((number == 0) && (value < 0) && suppress) {
            PANEL_RECT(x, y, x + 6, y + 7, 0, 8);
            break;
        }
    }
    if ((value < 0) & (suppress == 0)) {
        PANEL_RECT(x, y, x + 6, y + 7, 0, 8);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
