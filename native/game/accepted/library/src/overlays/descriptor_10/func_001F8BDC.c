#include "game/combat_draw_commands.h"

extern unsigned char D_801CEAAC, D_801CEAAD, D_801CEAAE;

void func_001F8BDC(unsigned char alpha)
{
    if (alpha) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE3000A01, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xD9000000, 0);
        COMBAT_DRAW_PAIR(0xFA000000, ((unsigned)D_801CEAAC << 24) |
                        (D_801CEAAD << 16) | (D_801CEAAE << 8) | alpha);
        COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF6FB);
        COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE44FC3BC, 0);
        COMBAT_DRAW_PAIR(0xE1000000, 0);
        COMBAT_DRAW_PAIR(0xF1000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}
