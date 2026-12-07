#include "overlays/descriptor_18_panels.h"
#include "game/scenario_panel_rect.h"

extern u8 D_8022A030[], D_8022A068[], D_8022A658[], D_8022A1D8[];
extern void *D_8022A654;
extern void func_0004ef34(void *, s32, s32);
extern void func_000523b4(s32);

static __inline__ ScriptPanel *find_panel(Panel *panel) {
    ScriptPanel *record = 0;
    s32 slot;
    for (slot = 0; slot < 4; slot++) {
        if (D_8022A698[slot].panel && D_8022A698[slot].panel == panel) {
            record = &D_8022A698[slot];
            break;
        }
    }
    return record;
}

void func_001C15C4(Panel *panel, s32 index) {
    ScriptPanel *record = find_panel(panel);
    s16 left;
    s16 top;
    u16 center_y;
    if (!record) for (;;) {}
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8022A030);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8022A068);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_8022A658);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFA000000, (u8)record->current_alpha);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)D_8022A654);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07098050);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x07167400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400400, 0x98050);
    COMBAT_DRAW_PAIR(0xF2000000, 0x7C0B0);
    left = record->x - record->current_width / 2;
    center_y = record->y;
    top = center_y - 11;
    PANEL_RECT(left, top, left + record->current_width, center_y + 10, 0, 24);
    top -= 3;
    PANEL_RECT(left - 16, top, left, top + 24, 0, 0);
    PANEL_RECT(left + record->current_width, top, left + record->current_width + 16, top + 24, 16, 0);
    func_000523b4(record->current_alpha);
    left = record->x - record->current_width / 2;
    func_001BDF84(left, record->y - 11, left + record->current_width, record->y + 10);
    func_0004ef34(D_8022A1D8, 0, 0);
    func_0004ef34(record->text, record->x - record->width / 2 + 8, record->y - 8);
}
