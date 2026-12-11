#include "game/scenario_panel_rect.h"
#include "overlays/descriptor_18_script_text.h"
typedef struct {
    u8 pad[0xC8];
    u8 *image, *palette;
} PanelTextures;
extern u8 D_8022A1D8[], D_8022A0B0[];
extern void func_0004ef34(void *, s32, s32);
extern void func_000523b4(s32);
extern void func_001BEF0C(Panel *, s32);
extern void func_00054164(void *, u8, u8, s32, s32, s32);

static __inline__ ScriptResource *find_panel(Panel *panel) {
    ScriptResource *record = 0;
    s32 slot;
    for (slot = 0; slot < 4; slot++) {
        if (D_8022A4E0[slot].panel && D_8022A4E0[slot].panel == panel) {
            record = &D_8022A4E0[slot];
            break;
        }
    }
    return record;
}

#define PICTURE_RECT(x0, y0, x1, y1, s, t) { \
    COMBAT_DRAW_PAIR(COMBAT_DRAW_FIELD(0xe7, 24, 8), 0); \
    { \
        CombatDrawCommand *rectangle = g_display_list_cursor++; \
        rectangle->first = COMBAT_DRAW_FIELD(0xe4, 24, 8) | COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(x1)), 12, 12) | \
                           COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(y1)), 0, 12); \
        rectangle->second = COMBAT_DRAW_FIELD(0, 24, 3) | COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(x0)), 12, 12) | \
                            COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(y0)), 0, 12); \
        COMBAT_DRAW_PAIR(COMBAT_DRAW_FIELD(0xe1, 24, 8), \
            COMBAT_DRAW_FIELD((PANEL_QUARTER(x0) < 0 ? (s16)(s) - PANEL_NEGATIVE(PANEL_DELTA(x0, 1 << 10)) : (s)), 16, 16) | \
            COMBAT_DRAW_FIELD(((t) << 5) - PANEL_CLIP(y0, (y0) << 2, 1 << 10), 0, 16)); \
        COMBAT_DRAW_PAIR(COMBAT_DRAW_FIELD(0xf1, 24, 8), \
            COMBAT_DRAW_FIELD(1 << 10, 16, 16) | COMBAT_DRAW_FIELD(1 << 10, 0, 16)); \
    } \
    COMBAT_DRAW_PAIR(COMBAT_DRAW_FIELD(0xe7, 24, 8), 0); \
}

void func_001C061C(Panel *panel, s32 index) {
    ScriptResource *record = find_panel(panel);
    u32 line;
    if (!record) for (;;) {}
    if (record->flags & 0x20) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        func_000523b4(panel->field18);
    } else func_001BEF0C(panel, index);
    func_001BDF84(panel->field2C - 4, panel->field30 - 4, panel->field34 + 4, panel->field38 + 4);
    for (line = 0; line < 4; line++) {
        if (record->rows[line]) func_0004ef34(record->rows[line], panel->field2C + (s16)record->field20,
                                            panel->field30 + (s16)record->field14 + line * 15);
    }
    func_0004ef34(D_8022A1D8, 0, 0);
    if (record->state == 3 && !(record->flags & 8)) {
        PanelList *list;
        s32 x, y;
        s32 frame;
        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        list = g_panel_list;
        COMBAT_DRAW_PAIR(0xFD100000, (u32)(((PanelTextures *)list)->palette + 0xA0));
        COMBAT_DRAW_PAIR(0xE8000000, 0);
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFD500000, (u32)(((PanelTextures *)list)->image + 0xB20));
        COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF3000000, 0x070FF200);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5400800, 0);
        COMBAT_DRAW_PAIR(0xF2000000, 0xFC03C);
        frame = (list->fieldD0 >> 2) & 3;
        if (record->flags & 0x20) x = panel->field34 - 16; else x = panel->field34 - 11;
        if (record->flags & 0x20) y = panel->field38 - 18; else y = panel->field38 - 16;
        PANEL_RECT(x, y, x + 15, y + 15, frame * 16, 0);
    }
    if (record->picture) {
        s32 texture_s;
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8022A0B0);
        COMBAT_DRAW_PAIR(0xFD100000, (u32)record->palette);
        COMBAT_DRAW_PAIR(0xE8000000, 0);
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFD500000, (u32)record->picture);
        COMBAT_DRAW_PAIR(0xF5500000, 0x07098160);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF3000000, 0x073BF19A);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5480A00, 0x98160);
        COMBAT_DRAW_PAIR(0xF2000000, 0x9C0BC);
        texture_s = record->flags & 1 ? -1280 : 0;
        PICTURE_RECT(panel->field2C + record->picture_x, panel->field30 + record->picture_y,
                     panel->field2C + record->picture_x + 40, panel->field30 + record->picture_y + 48,
                     texture_s, 0);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x4FC3BC);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    if (record->scroll_active) {
        s32 max_scroll = record->total_lines - record->lines;
        func_00054164(panel, record->scroll, max_scroll,
                      panel->field34 - 6, panel->field30, panel->field38 - 6);
    }
}
