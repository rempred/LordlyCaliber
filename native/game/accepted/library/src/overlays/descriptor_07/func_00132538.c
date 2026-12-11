#include "game/stage_map_draw.h"
#include "game/cutscene_panels.h"
#include "game/combat_draw_commands.h"
#include "game/indexed_record_lookup.h"

extern void *D_801F3614;
extern s16 D_801F0B50;
extern void *D_80214B48, *D_80214B60;
void func_000523b4(int value);
s8 *equipment_get_name(s32 selector);
void func_0004ef34(void *text, s32 x, s32 y);
void memset_00023780(void *buffer, s32 bytes);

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

void func_00132538(Panel *panel, s32 slot) {
    u8 buffer[128];
    s32 x, y, panel_x, panel_y;
    u16 selector;
    u16 label_id;

    if (!((Panel *)((u32)panel + slot * 2))->field18)
        return;
    panel_x = panel->field2C;
    panel_y = panel->field30;
    g_display_list_cursor->first = 0xE7000000;
    g_display_list_cursor->second = 0;
    g_display_list_cursor++;
    func_000523b4(((Panel *)((u32)panel + slot * 2))->field18);
    x = panel_x + 6;
    y = panel_y + 11;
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

    y = panel_y + 7;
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
    memset_00023780(buffer, 0x20);
    label_id = D_801F0B50;
    if (label_id) {
        void *text = label_id & 0x8000 ? equipment_get_name(label_id & 0x7FFF) : item_get_name(label_id);
        func_0004ef34(text, x + 24, y - 5);
        func_0004ef34(D_80214B60, x + 46, y + 10);
    } else {
        func_0004ef34(D_80214B48, x + 5, y + 2);
    }
}
