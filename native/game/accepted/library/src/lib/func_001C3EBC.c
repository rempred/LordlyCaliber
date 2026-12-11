#include "game/ovl18_table_panels.h"

extern u8 D_8022CD08[];
extern s32 D_8022A82C;
extern u16 D_8022D120;

static inline void close_selection_panel(void)
{
    Panel *panel = panel_find_by_id(0x5600);
    if (panel)
        panel_destroy(panel);
}

static inline void update_selection_panel(u32 index)
{
    if (index != D_802305C6.index) {
        TablePanel *entry = &D_8022D0C0[index];
        Panel *panel;
        void *data;
        close_selection_panel();
        data = entry->data;
        {
            u16 width = entry->width;
            u16 height = entry->height;
            s16 x = entry->x, y = entry->y;
            panel = panel_create(0x5600, 0x10, func_00052484, x, y, width, height);
        }
        *(void **)(panel->padD4 + 12) = data;
        func_000566f4(panel, 0x52057);
        D_802305C6.index = index;
    }
}

void func_001C3EBC(u32 index)
{
    Panel *panel;
    switch (D_802305C4) {
    case 0:
        update_selection_panel(index);
        {
            u16 *flags = &D_800E8100;
            if (*flags & 0x8000) {
                close_selection_panel();

                {
                    u8 *state = &D_802305C4;
                    *state = 1;
                    if (D_80196F58 == 18) {
                        *state = 9;
                        *flags |= 0x8000;
                        break;
                    }
                }
            } else if (*flags & 0x4000) {
                D_802305C4 = 2;
            }
            func_001BA4B0(0xC000);
        }
        break;
    case 1: {
        u16 *flags = &D_800E8100;
        *flags |= 0x8000;
    } break;
    case 2:
    case 3:
        update_selection_panel(index);
        {
            u8 *state = &D_802305C4;
            (*state)++;
        }
        mask_panel_inputs(0xFF3F);
        break;
    case 4:
        panel = func_00051eb0(0x107, 0, func_00052484, 160, 18, 160, 18, 28, 18, 292, 70);
        *(void **)(panel->padD4 + 12) = D_8022CD08;
        func_000566f4(panel, 0x52057);
        panel->content->field5F4 = 2;
        {
            u8 *state = &D_802305C4;
            (*state)++;
        }
        mask_panel_inputs(0xFF3F);
        break;
    case 5:
        if (g_panel_list->fieldD4 == 0) {
            D_802305C4 = 8;
        } else if (g_panel_list->fieldD4 == 1) {
            D_802305C4 = 6;
        }
        mask_panel_inputs(0xFF3F);
        break;
    case 6:
        if (!panel_find_by_id(0x107)) {
            u8 *state = &D_802305C4;
            (*state)++;
        }
        mask_panel_inputs(0xFF3F);
        break;
    case 7:
        if ((s16)--D_8022D120 < 0) {
            D_8022D120 = 10;
            D_802305C4 = 0;
        }
        mask_panel_inputs(0xFF3F);
        break;
    case 8:
        if (!panel_find_by_id(0x107)) {
            close_selection_panel();
            D_8022A82C = 0x84636384;
            D_802305C4 = 9;
        }
        func_001BA4B0(0xC000);
        mask_panel_inputs(0xFF3F);
        break;
    case 9:
        mask_panel_inputs(0xFF3F);
        break;
    }
    func_001BA4B0(0x1000);
}
