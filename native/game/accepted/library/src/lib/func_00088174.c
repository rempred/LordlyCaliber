#include "game/army_org_draw_calls.h"
#include "game/army_org.h"
#include "game/combat_draw_commands.h"
void func_00088174(void) {
    CombatDrawCommand *g = g_display_list_cursor;
    u8 *s = g_army_org_workspace;
    u8 *img;
    u8 *pal;
    g->first = 0xE3001001;
    g->second = 0x8000;
    img = (*(u8 * *)((u8 *)(s) + (8))) + 0x340;
    pal = (*(u8 * *)((u8 *)(s) + (4))) + 0x2B28;
    g_display_list_cursor = g + 1;
    func_00087b30(img, pal, 0x20, 0x32, 2);
}
