#include "game/scenario_19c760.h"
#include "common/types.h"
#include "game/combat_draw_commands.h"

#define POSITIVE(v) ((v) > 0 ? (v) : 0)
#define EDGE(v) ((u32)POSITIVE((s16)((v) * 4)) & 0xFFF)
#define CLIP_STEP(v) (((s32)(s16)((v) * 4) * 1024) >> 7)
/* A partially clipped glyph advances its texture coordinate by the clipped distance. */
#define NEGATIVE(v) ((v) < 0 ? (v) : 0)

static __inline__ void draw_digit(s32 digit_x, s32 y, s32 digit)
{
    s32 s, t;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE4000000 | (EDGE(digit_x + 6) << 12) | EDGE(y + 7),
                     (EDGE(digit_x) << 12) | EDGE(y));
    {
        CombatDrawCommand *cmd = g_display_list_cursor++;
        cmd->first = 0xE1000000;
        t = ((digit & 3) << 8) | 32;
        s = (digit / 4) * 256 + 0x520;
        cmd->second = (((u32)(s - ((s16)(digit_x * 4) < 0 ? NEGATIVE(CLIP_STEP(digit_x)) : 0)) << 16) |
                       ((t - (y * 4 < 0 ? NEGATIVE(CLIP_STEP(y)) : 0)) & 0xFFFF));
    }
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

void func_0019FF9C(s32 x, s32 y, s32 value, s32 digits)
{
    s32 suppress_zero = 0;
    s32 magnitude;
    s32 column, digit_x;

    magnitude = (value >= 0) ? value : (0u - (u32)value);
    if (digits == 0) {
        if (magnitude < 10)
            digits = 1;
        else if (magnitude < 100)
            digits = 2;
        else
            digits = 3;
    } else if (digits < 0) {
        digits = (s32)(0u - (u32)digits);
        suppress_zero = 1;
    }
    value = magnitude;
    digit_x = x + (digits - 1) * 6;
    for (column = 0; column < digits; ++column) {
        s32 digit = value % 10;
        if (((!suppress_zero) | (value != 0)) || column == 0) {
            draw_digit(digit_x, y, digit);
        }
        value /= 10;
        digit_x -= 6;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
