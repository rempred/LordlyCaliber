#include "common/types.h"
#include "game/combat_draw_commands.h"

#define SUBPIXEL(pixel) ((u32)(s32)((pixel) * 4.0f) & 0xFFF)

void func_001BDF84(s16 left, s16 top, s16 right, s16 bottom) {
    CombatDrawCommand *scissor;
    if (left < 0) left = 0;
    else if (left > 320) left = 320;
    if (top < 0) top = 0;
    else if (top > 240) top = 240;
    if (right < 0) right = 0;
    else if (right > 320) right = 320;
    if (bottom < 0) bottom = 0;
    else if (bottom > 240) bottom = 240;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    scissor = g_display_list_cursor++;
    scissor->first = 0xED000000 | SUBPIXEL(left < 0 ? 0 : left) << 12 |
                     SUBPIXEL(top < 0 ? 0 : top);
    scissor->second = (right == 320 ? 0x4FC000 : SUBPIXEL(right) << 12) |
                      (bottom == 240 ? 0x3BC : SUBPIXEL(bottom));
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
