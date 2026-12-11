#include "game/scenario_1a9290.h"
#include "game/stage_map_draw.h"
#include "game/cutscene_panels.h"
#include "game/combat_draw_commands.h"

extern void *D_801F3614;
extern s16 D_801F0B50;
void func_000523b4(int value);

#define PAIR COMBAT_DRAW_PAIR
#define COORD(n) (((u32)(n) * 4) & 0xFFF)
#define RECT(x, y) { \
    PAIR(0xE4000000 | (COORD((x) + 16) << 12) | COORD((y) + 16), (COORD(x) << 12) | COORD(y)); \
    PAIR(0xE1000000, 0); \
    PAIR(0xF1000000, 0x04000400); \
}
#define LOAD_ICON(tex, pal) { \
    PAIR(0xFD500000, (u32)(tex)); \
    PAIR(0xF5500000, 0x07000000); \
    PAIR(0xE6000000, 0); \
    PAIR(0xF3000000, 0x0707F400); \
    PAIR(0xE7000000, 0); \
    PAIR(0xF5480400, 0); \
    PAIR(0xF2000000, 0x0003C03C); \
    PAIR(0xFD100000, (u32)(pal)); \
    PAIR(0xE8000000, 0); \
    PAIR(0xF5000100, 0x07000000); \
    PAIR(0xE6000000, 0); \
    PAIR(0xF0000000, 0x073FC000); \
    PAIR(0xE7000000, 0); \
}

void func_001AF188(Panel *panel, s32 slot) {
    s32 x, y, panel_x, panel_y;
    u16 selector;

    if (!((Panel *)((u32)panel + slot * 2))->field18)
        return;
    panel_x = panel->field2C;
    panel_y = panel->field30;
    g_display_list_cursor->first = 0xE7000000;
    g_display_list_cursor->second = 0;
    g_display_list_cursor++;
    y = panel_y + 16;
    func_000523b4(((Panel *)((u32)panel + slot * 2))->field18);
    x = panel_x + 12;
    PAIR(0xE3001001, 0);
    PAIR(0xFD180000, (u32)((PanelImages *)&D_801EB288)->frame);
    PAIR(0xF5180000, 0x07094150);
    PAIR(0xE6000000, 0);
    PAIR(0xF3000000, 0x070FF100);
    PAIR(0xE7000000, 0);
    PAIR(0xF5180800, 0x00094150);
    PAIR(0xF2000000, 0x0003C03C);
    PAIR(0xE7000000, 0);
    RECT(x, y);
    PAIR(0xE7000000, 0);

    y = panel_y + 12;
    PAIR(0xE7000000, 0);
    PAIR(0xE3001001, 0x8000);
    selector = D_801F0B50;
    if (selector & 0x8000) {
        LOAD_ICON((u8 *)((PaletteSlot *)&D_801EB28C)->palette + 0x200, ((PanelImages *)&D_801EB288)->palette);
    } else {
        LOAD_ICON((u8 *)D_801F3614 + ((selector << 8) + 0x100), D_801F3614);
    }
    PAIR(0xE7000000, 0);
    RECT(x, y);
    PAIR(0xE7000000, 0);
    PAIR(0xE7000000, 0);
}
