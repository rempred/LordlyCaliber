#include "game/cutscene_panels.h"
#include "game/sound_channel_services.h"

extern SoundChannel D_800EB1F0;
extern u16 D_800C4B28, D_800E8100, D_800E79B0, D_800E8700;
extern void func_00052284(Panel *panel);
extern void func_00055014(Panel *panel);

static __inline__ Panel *last_panel_of_kind(u16 kind)
{
    Panel *panel;
    Panel *found;

    panel = g_panel_list->link04;
    found = 0;
    if (panel) {
        do {
            s32 tag = panel->field16;
            if (!(tag & 0xff00) && (tag & 0xff) == kind) {
                found = panel;
            } else if ((panel->field16 & 0xff00) == kind) {
                found = panel;
            }
            panel = panel->link04;
        } while (panel);
    }
    return found;
}

s32 func_00055454(Panel *panel)
{
    PanelContent *content;
    Panel *selection;
    s32 linked;
    s32 result = -1;
    /* The retail stack frame reserves sixteen bytes below the saved registers. */
    u32 frame_slots[4];

    if (!panel || !g_panel_list || !g_panel_list->link04) {
        goto missing;
    }
    if (g_panel_list->fieldD2) {
        return -1;
    }
    if (panel->field16 & 4) {
        panel = last_panel_of_kind(0x100);
        selection = last_panel_of_kind(4);
        linked = 1;
    } else {
        selection = panel;
        linked = 0;
    }
    if (!panel) {
        goto missing;
    }
    content = panel->content;
    if (content) {
        goto dispatch;
    }
missing:
    return result;

dispatch:
    switch (content->field5F0) {
    case 0:
        if ((panel->flags & 4) && content->field5FC < content->field5F4) {
            if (g_panel_list->fieldD0 % content->field5FE == 0) {
                content->field5FD++;
            }
            if (content->field5FD >= content->field5F3) {
                content->field5FD = 0;
                content->field5FC++;
            }
        }
        if (content->field5F1 && (D_800C4B28 & 0x10)) {
            content->field5F0 = 1;
        } else if (content->field5F1 + content->field5F4 < content->field5F5) {
            if (D_800E8100 & 0x8000) {
                func_0003fb94(&D_800EB1F0, 3);
                content->field5F1 += content->field5F4;
                content->field5FC = 0;
            }
        } else if (content->field5F7) {
            content->field5F0 = 5;
        } else if (D_800E8100 & 0xc000) {
            u8 busy = 0;
            switch (panel->field16 & 0xff00) {
            case 4: case 0x100: case 0x200: case 0x1000:
                if (*(u16 *)&panel->field28) busy++;
                break;
            }
            if (!busy) {
                func_0003fb94(&D_800EB1F0, 25);
                content->field5F0 = 3;
                result = -2;
            }
        }
        if (content->field5F2 < content->field5F1) {
            content->field5F2 = content->field5F1;
        }
        break;
    case 1:
        if (D_800E79B0 & 0x10) {
            u8 previous = content->field5F1;
            if (D_800E8700 & 0x800) {
                content->field5F1 = previous - 1 > 0 ? previous - 1 : 0;
            } else if (D_800E8700 & 0x400) {
                content->field5F1 = previous + 1 <= content->field5F2 ? previous + 1 : previous;
            }
            if (previous != content->field5F1) {
                func_0003fb94(&D_800EB1F0, 2);
            }
        } else {
            content->field5F0 = 2;
        }
        break;
    case 2:
        if (D_800C4B28 & 0x10) {
            content->field5F0 = 1;
        } else if (content->field5F1 < content->field5F2) {
            if (g_panel_list->fieldD0 & 1) {
                func_0003fb94(&D_800EB1F0, 2);
                content->field5F1++;
            }
        } else {
            content->field5F0 = 0;
        }
        break;
    case 3:
        func_00052284(panel);
        content->field5F0++;
        break;
    case 5:
        func_00055014(panel);
        content->field5F0++;
        break;
    case 6:
        if (*(u16 *)&panel->field28) break;
        if (D_800E8100 & 0x8000) {
            if (linked && *(s8 *)&selection->field22) {
                func_0003fb94(&D_800EB1F0, 1);
            } else {
                func_0003fb94(&D_800EB1F0, 6);
            }
            func_00052284(selection);
            result = *(s8 *)&selection->field22;
            content->field5F0 = 3;
        } else if (D_800E8100 & 0x4000) {
            if (selection->field24 != -1) {
                func_0003fb94(&D_800EB1F0, 1);
                result = (s8)(selection->field22 = selection->field24);
                func_00052284(selection);
                content->field5F0 = 3;
            }
        } else if (content->field5F1 && (D_800C4B28 & 0x10)) {
            panel->field22 = selection->field22;
            func_00052284(selection);
            content->field5F0 = 1;
        } else {
            s32 previous;
            u16 buttons = D_800E8700;
            s8 value;

            if (buttons & 0x800) {
                s32 index = *(s8 *)&selection->field22;
                previous = (s8)index;
                value = index ? previous - 1 : 0;
                selection->field22 = value;
                previous = (u8)previous;
            } else if (buttons & 0x400) {
                s32 index = *(s8 *)&selection->field22;
                linked = (s8)selection->field25;
                previous = (s8)index;
                index = *(s8 *)&selection->field22 + 1;
                value = (index < linked) + previous;
                previous = (u8)previous;
                selection->field22 = value;
            } else {
                break;
            }
            if (previous != (s8)value) {
                func_0003fb94(&D_800EB1F0, 2);
            }
        }
        break;
    }
    return g_panel_list->fieldD4 = result;
}
