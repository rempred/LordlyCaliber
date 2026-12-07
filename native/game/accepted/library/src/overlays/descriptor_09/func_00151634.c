#include "game/ovl09_draw.h"
#include "game/combat_draw_commands.h"

extern int __builtin_abs(int);

#define COORD(v) ((short)((v) * 4))
#define CLAMPED(v) (COORD(v) > 0 ? COORD(v) : 0)
#define CORNER(x, y) (COMBAT_DRAW_FIELD(CLAMPED(x), 12, 12) | COMBAT_DRAW_FIELD(CLAMPED(y), 0, 12))
#define MIN_ZERO(v) ((v) < 0 ? (v) : 0)
#define CLIP_OFFSET(v) MIN_ZERO(((int)COORD(v) * 1024) >> 7)

void func_00151634(int left, int y, unsigned int value, int digits)
{
    int suppress = 0;
    int magnitude;
    int number = (int)value;
    int index, digit, column, x;
    magnitude = __builtin_abs(number);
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
    for (index = 0; index < digits; index++) {
        digit = number % 10;
        column = digit;
        if (digit != 0) --column;
        if ((suppress && number == 0) && index != 0) goto advance;
        {
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR((0xE4000000 | COMBAT_DRAW_FIELD(CLAMPED(x + 7), 12, 12)) | COMBAT_DRAW_FIELD(CLAMPED(y + 9), 0, 12), CORNER(x, y));
            COMBAT_DRAW_PAIR(0xE1000000,
                COMBAT_DRAW_FIELD((column * 224) -
                    (COORD(x) < 0 ? CLIP_OFFSET(x) : 0), 16, 16) |
                COMBAT_DRAW_FIELD((digit ? 0x200 : 0x340) -
                    (y * 4 < 0 ? CLIP_OFFSET(y) : 0), 0, 16));
            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
advance:
        number /= 10;
        x -= 7;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
