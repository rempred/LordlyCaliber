/*
 * Draw a waypoint panel's type icon, route number and name.
 * Use the high and low nibbles of the content key to choose the icon tiles.
 */
#include "game/scenario_loader_165fc0.h"
#include "game/combat_draw_commands.h"
#include "game/texture_load_calls.h"
extern u8 D_80213648[];
extern u8 D_8018F480;
extern u16 D_8021EB50[];
void func_000523b4(int);
void func_0004cb6c(s32 x0, s32 y0, s32 x1, s32 y1, s32 s, s32 t, s32 tile);
void func_0004ef34(void *, int, int);
typedef struct {
    signed char name[0x600];
    s32 flags;
} Rec165;
typedef struct {
    u8 pad0[0x18];
    s16 alpha[10];
    s32 x;
    s32 y;
    u8 pad34[0xD0 - 0x34];
    Rec165 *rec;
} Win165;
void func_001677A8(struct Panel *panel, s32 k) {
    Win165 *w = (Win165 *)panel;
    s32 x;
    s32 y;
    Rec165 *d;
    s32 f;
    s32 s;
    if (w->alpha[k] == 0) {
        return;
    }
    x = w->x;
    y = w->y;
    d = w->rec;
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE7000000); _g->second = (0); };
    func_000523b4(w->alpha[k]);
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xDE000000); _g->second = ((u32)D_80213648); };
    D_8018F480 = 0;
    f = d->flags & 0xF0;
    if (f == 0) {
        s = 0;
    } else if (f == 0x10) {
        s = 12;
    } else {
        s = (f == 0x20) ? 24 : 0;
    }
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE3001001); _g->second = (0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xFD100000); _g->second = ((u32)D_8021EB50); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xF5100000); _g->second = (0x7000000); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE6000000); _g->second = (0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xF3000000); _g->second = (0x70FF200); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE7000000); _g->second = (0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xF5100800); _g->second = (0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xF2000000); _g->second = (0x3C03C); };
    func_0004cb6c(x + 1, y + 1, x + 16, y + 16, 0, 0, 0);
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE7000000); _g->second = (0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE3001001); _g->second = (0x8000); };
    func_000E4BE0(0x218E9B4, 4, 1);
    func_0004cb6c(x + 4, y + 4, x + 15, y + 15, s, 0, 0);
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE7000000); _g->second = (0); };
    f = d->flags & 0xF;
    if (f == 0) {
        s = 0;
    } else if (f == 1) {
        s = 7;
    } else {
        s = (f == 2) ? 14 : 0;
    }
    func_000E4BE0(0x218E9B4, 0, 0x23);
    func_0004cb6c(x + 9, y + 1, x + 16, y + 8, 0, s, 0);
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE7000000); _g->second = (0); };
    func_0004ef34(d->name, x + 0x14, y + 1);
}
