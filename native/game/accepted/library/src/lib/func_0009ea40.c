#include "game/army_org_draw_calls.h"
#include "game/army_org.h"
#include "game/combat_draw_commands.h"

typedef struct {
    u8 pad0[4];
    u8 *img;
    u8 *pal;
} Res87;
void func_00087dec(void *pal, void *img, u16 w, u16 h);
typedef struct {
    u8 pad0[0xC];
    s32 x;
    s32 y;
    s32 w;
    s32 h;
    u8 pad1C[0xE0 - 0x1C];
    s16 alpha[1];
} WinG87;
typedef struct {
    u8 pad0[4];
    struct Ent87 {
        s16 x;
        s16 y;
        u8 f;
        u8 pad[5];
    } e[8];
    s32 n;
    s32 id;
} Slot87;
typedef struct {
    u8 pad0[0x30];
    u8 *p30;
    void *p34[2];
    u8 *p3C;
    void *p40[2];
    u8 pad48[8];
    u8 *p50;
    u8 *p54;
    u8 pad58[0x78 - 0x58];
    s32 cur78;
    u8 pad7C[0x1AB8 - 0x7C];
    Slot87 slot[2];
    u8 pad1B70[0x1BD0 - 0x1B70];
    s32 slotSel;
} Main87;

void func_00087b30(void *pal, void *img, u16 w, u16 h, u16 mode);

void func_0009ea40(s32 unused, s32 window_address, u8 k) {
    WinG87 *w = (WinG87 *)window_address;
    s16 alpha = w->alpha[k];
    s32 x = w->x;
    s32 y = w->y;
    Slot87 *sl;
    if (alpha == 0) {
        return;
    }
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xFA000000); _g->second = (alpha | 0xFFFFFF00); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE3000C00); _g->second = (0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE3001201); _g->second = (0); };
    if (alpha == 0xFF) {
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE200001C); _g->second = (0xF0A7008); };
    } else {
        { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE200001C); _g->second = (0x504240); };
    }
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xFC119623); _g->second = (0xFF2FFFFF); };
    sl = &((Main87 *)g_army_org_workspace)->slot[((Main87 *)g_army_org_workspace)->slotSel];
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE7000000); _g->second = (0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xED000000); _g->second = (0x4FC3BC); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE7000000); _g->second = (0); };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = (0xE3001001); _g->second = (0x8000); };
    func_00087b30(((Res87 *)g_army_org_workspace)->pal + 0x5A0, ((Res87 *)g_army_org_workspace)->img + 0x4778, 0x20, 0x1B, 2);
    func_00087200(x, y, 0x77);
    func_00087200((x + 0x56), y, 0x78);
    func_00087b30(((Res87 *)g_army_org_workspace)->pal + 0x5A0, ((Res87 *)g_army_org_workspace)->img + 0x4928, 0x10, 0x1B, 0xC);
    func_00087200((x + 0x1A), y, 0x79);
    func_00087b30(((Main87 *)g_army_org_workspace)->p3C, ((Main87 *)g_army_org_workspace)->p54 + sl->e[((Main87 *)g_army_org_workspace)->cur78].f * 0x1A0, 0x40, 0xD, 2);
    func_00087200((x + 0x18), y + 6, 0x58);
    func_00087dec(((Main87 *)g_army_org_workspace)->p30, ((Main87 *)g_army_org_workspace)->p50 + (sl->e[((Main87 *)g_army_org_workspace)->cur78].f << 8), 0x10, 0x10);
    func_00087200((x + 5), y + 5, 0x1B);
}
