#include "game/scenario_loader_draw.h"
extern void func_0004f2ac(u8 *text, s32 x, s32 y);
extern void func_000577a0(s32 x, s32 y);
extern int event_flag_test(s16 flag);

void func_002971B4(Panel *panel, s32 index) {
    s32 x = 0;
    s32 y = 0;
    s32 cursor_x = 0;
    s32 row;
    s32 selected;
    PanelContent *content;
    s16 kind;

    if (PANEL_ALPHA(panel, index) == 0) {
        return;
    }
    content = panel->content;
    kind = content->field5FD;
    switch (kind) {
    case 6:
        x = panel->field2C + 8;
        y = panel->field30 + 8;
        cursor_x = panel->field2C + 2;
        break;
    case 11:
        x = panel->field2C + 22;
        y = panel->field30 + 6;
        cursor_x = panel->field2C;
        break;
    case 16:
        x = panel->field2C + 8;
        y = panel->field30 + 8;
        cursor_x = panel->field2C + 3;
        break;
    }
    selected = content->field5FC - content->field5F1;
    func_000523b4(PANEL_ALPHA(panel, index));
    for (row = 0; row < content->field5F4; row++) {
        if (content->field5F1 + row < content->field5F5) {
            func_0004f2ac(panel->content->rows[row], x, y + row * content->field5F6);
        }
    }
    func_000577a0(cursor_x, y + selected * content->field5F6);
    if (kind == 11) {
        s32 flag = event_flag_test(1) == 1;
        if (g_cutscene_panel_params->field18 != flag + 1) {
            func_00291194(2, panel);
        } else {
            func_00291194(5, panel);
        }
    } else {
        func_00291194(3, panel);
        func_00291194(4, panel);
    }
}
