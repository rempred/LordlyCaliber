#include "common/types.h"
#include "game/combat_draw_commands.h"

typedef struct { void *digits[10]; } DigitTable;
extern const DigitTable D_801A81EC;
void func_0004ef34(void *text, s32 x, s32 y);
extern int __builtin_abs(int);

void func_00081474(s32 left, s32 y, s32 value, s32 digits)
{
    DigitTable table = D_801A81EC;
    s32 suppress = 0;
    s32 i, digit, remaining, x, width;

    value = __builtin_abs(value);
    if (digits == 0) {
        width = value < 10 ? 1 : value < 100 ? 2 : 3;
    } else if (digits < 0) {
        width = -digits;
        suppress = 1;
    } else width = digits;
    remaining = value;
    x = left + (width - 1) * 12;
    for (i = 0; i < width; i++) {
        digit = remaining % 10;
        if ((suppress && remaining == 0) && i != 0) goto advance;
        func_0004ef34(table.digits[digit], x, y);
advance:
        remaining /= 10;
        x -= 12;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
