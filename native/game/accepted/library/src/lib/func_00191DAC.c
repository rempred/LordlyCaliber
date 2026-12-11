#include "game/scenario_18f100_panels.h"
#include "game/combat_draw_commands.h"
void D_80200A38(int x, int y);
void func_00191DAC(int x, int y) {
    CombatDrawCommand *g;
    D_80200A38(x, y);
    g = g_display_list_cursor++;
    g->first = 0xE7000000;
    g->second = 0;
}
