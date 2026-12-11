#include "common/types.h"

extern s16 D_800B17B8, D_800B17BA, D_800B17BC;
void text_draw_string(const u8 *text);

void text_draw_string_xy(const u8 *text, s32 x, s32 y)
{
    D_800B17B8 = x;
    D_800B17BA = x;
    D_800B17BC = y;
    text_draw_string(text);
}
