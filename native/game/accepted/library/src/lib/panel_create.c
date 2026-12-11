#include "game/panel_constructor.h"

extern void *resource_alloc(u32 bytes);

Panel *panel_create(u16 kind, u8 flags, PanelCallback callback,
                     s16 x0, s16 y0, s16 x1, s16 y1)
{
    PanelList *head;
    Panel *panel;
    Panel *previous;
    if (!g_panel_list) {
        return 0;
    }
    previous = 0;
    for (panel = g_panel_list->link04; panel; panel = panel->link04) {
        previous = panel;
    }
    panel = resource_alloc(sizeof(Panel));
    if (previous) {
        previous->link04 = panel;
    } else {
        g_panel_list->link04 = panel;
    }
    panel->link00 = previous;
    panel->link04 = 0;
    *(PanelCallback *)(panel->pad08) = callback;
    *(s32 *)(panel->pad08 + 4) = 0;
    *(s32 *)(panel->pad08 + 8) = 0;
    panel->flags = flags | 0x88;
    panel->field28 = 0;
    panel->field26 = 0;
    panel->field16 = kind;
    panel->field18 = 0xff;
    panel->field2C = panel->field4C = x0;
    panel->field30 = panel->field50 = y0;
    panel->field34 = panel->field54 = x1;
    panel->field38 = panel->field58 = y1;
    panel->vertices[0].field_04 = 0;
    panel->vertices[0].field_06 = 0;
    panel->vertices[0].field_0C[0] = 0xb5;
    panel->vertices[0].field_0C[1] = 0xb5;
    panel->vertices[0].field_0C[2] = 0xb5;
    panel->vertices[0].field_0C[3] = 0xff;
    panel->vertices[1].field_04 = 0;
    panel->vertices[1].field_06 = 0;
    panel->vertices[1].field_0C[0] = 0xd5;
    panel->vertices[1].field_0C[1] = 0xd5;
    panel->vertices[1].field_0C[2] = 0xd5;
    panel->vertices[1].field_0C[3] = 0xff;
    panel->vertices[2].field_04 = 0;
    panel->vertices[2].field_06 = 0;
    panel->vertices[2].field_0C[0] = 0xff;
    panel->vertices[2].field_0C[1] = 0xff;
    panel->vertices[2].field_0C[2] = 0xff;
    panel->vertices[2].field_0C[3] = 0xff;
    panel->vertices[3].field_04 = 0;
    panel->vertices[3].field_06 = 0;
    panel->vertices[3].field_0C[0] = 0xe0;
    panel->vertices[3].field_0C[1] = 0xe0;
    panel->vertices[3].field_0C[2] = 0xe0;
    panel->vertices[3].field_0C[3] = 0xff;
    func_00056a1c(panel, x0, y0, x1, y1);
    head = g_panel_list;
    panel->content = 0;
    *(void **)((u8 *)panel + 0xe0) = 0;
    head->count++;
    return panel;
}
