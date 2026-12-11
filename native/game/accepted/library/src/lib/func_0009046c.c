#include "game/army_org_menu_list.h"
#include "game/army_org.h"
#include "game/army_org_draw_calls.h"
#include "game/army_org_panel_border.h"
#include "game/scenario_panel_rect.h"

typedef struct {
    s16 cursor;
    u16 first;
    u8 reserved[4];
    s16 alternate;
} PanelMenuSelection;

extern s8 *D_801EE3C8[], *D_801EE3E0[];
extern void func_00050604(void);
extern void func_00050614(void);
extern void func_0004ef34(void *text, s32 x, s32 y);
extern s32 strlen(const s8 *text);
extern u8 D_06000080[];

#define LOAD_PANEL_PALETTE(address) { \
    COMBAT_DRAW_PAIR(0xFD100000, (u32)(address)); \
    COMBAT_DRAW_PAIR(0xE8000000, 0); \
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
}

void func_0009046c(PanelBorderAssets *assets, PanelMenuSelection *selection, u8 list, s32 row, s32 x, s32 y)
{
    s32 adjustment = 0, palette;
    u8 label, flags;
    s8 *text;
    s32 index;

    if (list) {
        u8 group = g_army_org_workspace[0x9D];
        label = D_80193A51[group].values[row + selection->first];
        flags = D_80193A51[group].flags[row + selection->first];
    } else {
        index = row + selection->first;
        label = D_801939E9[(u8)((g_army_org_workspace + g_army_org_workspace[0x9D])[0x1E00] - 1)].values[index];
        flags = D_801939E9[(u8)((g_army_org_workspace + g_army_org_workspace[0x9D])[0x1E00] - 1)].flags[index];
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    row += selection->first;
    if (row == selection->cursor) {
        palette = 1;
        if (g_army_org_workspace[0x9A] != 0) adjustment = 4;
    } else {
        palette = 0;
        if (row == selection->alternate && g_army_org_workspace[0x9A] == 5) {
            palette = 2;
            adjustment = 4;
        }
    }
    x += adjustment;
    func_0008fa7c(assets, x, y, 72, palette);
    func_00087b30(assets->palette + 0x80, assets->image + 0x240, 16, 64, 1);
    PANEL_RECT(x + 40, y, x + 56, y + 16, 0, (flags & 1) * 16);
    {
        u8 *palette_image = assets->palette + 0xA0;
        LOAD_PANEL_PALETTE(palette_image);
    }
    PANEL_RECT(x + 56, y, x + 72, y + 16, 0, ((~flags & 1) * 16) + 32);
    if (palette) {
        func_00050604();
        LOAD_PANEL_PALETTE(D_06000080);
    }
    if (list == 0) {
        text = D_801EE3C8[label];
    } else {
        text = D_801EE3E0[label];
    }
    func_0004ef34(text, (u32)strlen(text) < 5 ? x + 8 : x + 4, y);
    func_00050614();
}
