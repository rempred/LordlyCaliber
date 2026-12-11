#include "game/loader_2447a0_texture.h"

#include "game/descriptor_15_tasks.h"

void func_001E175C(s32 character, s32 x, s32 y)
{
    Descriptor15TaskScene *state = D_801B94B8;
    s32 index = character - 'A';
    s32 column = (index % 16) * 16;
    s32 row = (index / 16) * 16;
    {
        u8 *pixels;
        CombatDrawCommand *command = g_display_list_cursor;
        command->first = 0xFD08007F;
        pixels = state->fieldD0;
        g_display_list_cursor = command + 1;
        command->second = (u32)pixels + 32;
    }
    COMBAT_DRAW_PAIR(0xF5080200, 0x07080200);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF4000000 | COMBAT_DRAW_FIELD(column * 2, 12, 12) | COMBAT_DRAW_FIELD(row * 4, 0, 12),
                     0x07000000 | COMBAT_DRAW_FIELD((column + 16) * 2, 12, 12) | COMBAT_DRAW_FIELD((row + 16) * 4, 0, 12));
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5000200, 0x00080200);
    COMBAT_DRAW_PAIR(0xF2000000 | COMBAT_DRAW_FIELD(column * 4, 12, 12) | COMBAT_DRAW_FIELD(row * 4, 0, 12),
                     COMBAT_DRAW_FIELD((column + 16) * 4, 12, 12) | COMBAT_DRAW_FIELD((row + 16) * 4, 0, 12));
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    DRAW_STRIP(x * 4, y * 4, (x + 16) * 4, (y + 16) * 4, column, row);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
