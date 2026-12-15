/*
 * Draw active opening panels 6 through 11 with func_001D6148.
 * This pass follows the selected image and precedes the animation passes.
 */
#include "game/combat_draw_commands.h"
#include "game/descriptor_15_panel.h"
s32 func_001D6148(Descriptor15Panel *data, s32 mode, s32 x, s32 y);
static inline u8 *Panel1D4(u32 i) {
    u8 *r = ((void *)0);
    if (i < 13) {
        u8 *e = D_801B81B0 + i * 0x90;
        r = (u8 *)((s32)e & -((*(s32 *)((u8 *)(e) + (0x4C))) != 0));
    }
    return r;
}
void func_001D741C(void) {
    CombatDrawCommand *g;
    s32 i;
    g = g_display_list_cursor++;
    g->first = 0xE7000000;
    g->second = 0;
    g = g_display_list_cursor++;
    g->first = 0xE7000000;
    g->second = 0;
    g = g_display_list_cursor++;
    g->first = 0xE3000A01;
    g->second = 0;
    g = g_display_list_cursor++;
    g->first = 0xE7000000;
    g->second = 0;
    g = g_display_list_cursor++;
    g->first = 0xE3001001;
    g->second = 0;
    for (i = 6; i < 12; i++) {
        u8 *o = Panel1D4(i);
        if (o != ((void *)0)) {
            func_001D6148((Descriptor15Panel *)o, 1, 0, 0);
        }
    }
}
