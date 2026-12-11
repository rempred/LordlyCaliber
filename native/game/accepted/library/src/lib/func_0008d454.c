#include "game/army_org_draw_calls.h"
#include "game/army_org.h"
#include "game/combat_draw_commands.h"

typedef struct {
    u32 w0;
    u32 w1;
} Gfx;
typedef struct {
    u8 pad0[0x2C];
    u8 *p2C;
} Main87;
extern Gfx D_06004830[];


void func_0008d454(s32 x, s32 y, u8 a) {
    u16 f = a / (100.0f / 7.0f);
    if (f >= 7) {
        f = 6;
    }
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE7000000); _g->second = (0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE3000C00); _g->second = (0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xDE000000); _g->second = ((u32)D_06004830); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xD7000002); _g->second = (0x80008000); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xFD500000); _g->second = ((u32)(((Main87 *)g_army_org_workspace)->p2C + f * 256)); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xF5500000); _g->second = (0x7000000); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE6000000); _g->second = (0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xF3000000); _g->second = (0x707F400); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE7000000); _g->second = (0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xF5400400); _g->second = (0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xF2000000); _g->second = (0x7C03C); };
    func_00087200(x, y, 9);
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xD7000000); _g->second = (0x80008000); };
}
