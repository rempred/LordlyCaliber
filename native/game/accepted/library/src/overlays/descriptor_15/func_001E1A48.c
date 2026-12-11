#include "game/descriptor_15_tasks.h"
#include "game/combat_draw_commands.h"

extern s8 D_801B942C[][2];

void func_001E1A48(u8 *initial_text, s32 x, s32 y)
{
    u8 *text = initial_text;
    Descriptor15TaskScene *scene = D_801B94B8;
    u32 character;
    COMBAT_DRAW_PAIR(0xFD100000, (u32)scene->fieldD0);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    while (*text != 0) {
        character = *text++;
        if ((u32)(character - 'A') >= 0x3B) {
            if (character == '3') character = 0x7C;
            else if (character == '&') character = 0x7D;
            else if (character == '.') character = 0x7B;
            else if (character == ',') character = 0x7E;
            else {
                x += 8;
                continue;
            }
        }
        x -= D_801B942C[character - 'A'][0];
        func_001E175C(character, x, y);
        x += 16 - D_801B942C[character - 'A'][1];
    }
}
