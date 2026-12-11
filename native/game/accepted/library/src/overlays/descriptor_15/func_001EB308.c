#include "common/types.h"
#include "game/combat_draw_commands.h"

extern u8 *D_801B989C;
extern s8 D_801B9820[][2];
void func_001EB030(s32 character, s32 x, s32 y);

void func_001EB308(u8 *string, s32 x, s32 y)
{
    u8 *state = D_801B989C;
    u8 *text;
    s32 character, index;
    text = string;
    {
        u8 *pixels;
        CombatDrawCommand *command = g_display_list_cursor;
        command->first = 0xFD100000;
        pixels = *(u8 **)(state + 8);
        g_display_list_cursor = command + 1;
        command->second = (u32)pixels;
    }
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);

    while (*text) {
        character = *text;
        text++;
        if (character < 'A' || character > '{') {
            if (character == '3') character = '|';
            else if (character == '&') character = '}';
            else {
                x += 8;
                continue;
            }
        }
        index = character - 'A';
        x -= D_801B9820[index][0];
        func_001EB030(character, x, y);
        x += 16 - D_801B9820[index][1];
    }
}
