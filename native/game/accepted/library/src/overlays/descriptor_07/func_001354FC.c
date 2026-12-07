#include "game/dialog134.h"
extern u8 func_0004f2e4(u8, s32);

static inline s32 measure_option(u8 *text, s32 *width)
{
    s32 length = 0;
    while (*text) {
        s32 glyph_width = func_0004f2e4(*text, 0);
        if (glyph_width == 11) {
            ++text;
            length += 2;
        } else {
            ++length;
        }
        ++text;
        *width += glyph_width;
    }
    return length;
}

static inline s32 option_left(s32 right, s32 width, s32 second_width)
{
    if (width < second_width) width = second_width;
    return right - width - 16;
}

void func_001354FC(Dialog134 *dialog, s32 *rectangles)
{
    /* Retail accumulates into both stack words without clearing them. */
    s32 first_width, second_width;
    s32 left, right, bottom, center;
    dialog->len0 = measure_option((u8 *)dialog->opt0, &first_width);
    dialog->len1 = measure_option((u8 *)dialog->opt1, &second_width);
    right = dialog->w2;
    left = option_left(right - 22, first_width, second_width);
    bottom = dialog->h2;
    center = (left + right) / 2;
    *rectangles++ = center - 2;
    *rectangles++ = bottom + 1;
    *rectangles++ = center + 2;
    *rectangles++ = bottom + 3;
    *rectangles++ = left;
    *rectangles++ = bottom + 1;
    *rectangles++ = right;
    *rectangles = bottom + 37;
}
