#include "game/loader_scene.h"
#include "game/cutscene_panels.h"
#include "game/sound_channel_services.h"

void func_00052284(Panel *panel);
extern SoundChannel D_800EB1F0;
extern u16 D_800E8100, D_800E8700;
void func_00055014(Panel *panel);

typedef struct {
    u8 prefix[0x22];
    s8 cursor;
    u8 fields23[2];
    s8 count;
} PanelCursor;

s32 func_002A6BE4(Panel *panel)
{
    Panel *selection;
    /* The retail frame reserves eight local bytes. */
    u8 frame_padding[8];
    s32 result = -1;
    s32 secondary;
    PanelContent *content;

    (void)frame_padding;
    g_panel_list->fieldD4 = result;
    if (panel->field16 & 4) {
        panel = func_0005526c(0x100);
        selection = func_0005526c(4);
        secondary = 1;
    } else {
        selection = panel;
        secondary = 0;
    }
    if (!panel || !(content = panel->content)) {
        return result;
    }
    switch (content->field5F0) {
    case 0:
        if (content->field5F7) {
            content->field5F0 = 5;
        }
        break;
    case 3:
        break;
    case 5:
        func_00055014(panel);
        content->field5F0++;
        break;
    case 6:
        if (panel->field18 == 0xFF && (u16)panel->field28 == 0) {
            u16 buttons = D_800E8100;
            if (buttons & 0x8000) {
                if (secondary && ((PanelCursor *)selection)->cursor) {
                    func_0003fb94(&D_800EB1F0, 1);
                } else {
                    func_0003fb94(&D_800EB1F0, 6);
                }
                func_00052284(selection);
                if (selection != panel) {
                    func_00052284(panel);
                }
                result = (s8)selection->field22;
                content->field5F0 = 3;
            } else if (buttons & 0x4000) {
                if (selection->field24 != -1) {
                    func_0003fb94(&D_800EB1F0, 1);
                    {
                        u8 index = (u8)selection->field24;
                        selection->field22 = index;
                        result = (s8)index;
                    }
                    func_00052284(selection);
                    if (selection != panel) {
                        func_00052284(panel);
                    }
                    content->field5F0 = 3;
                }
            } else {
                PanelCursor *cursor = (PanelCursor *)selection;
                u16 directions = D_800E8700;
                if (directions & 0x800) {
                    u16 previous;
                    s32 current;
                    s8 value;
                    current = cursor->cursor;
                    previous = current;
                    value = current ? (s8)previous - 1 : 0;
                    selection->field22 = value;
                    if ((u8)previous != value) {
                        func_0003fb94(&D_800EB1F0, 2);
                    }
                } else if (directions & 0x400) {
                    u8 previous;
                    s8 value;
                    previous = cursor->cursor;
                    value = (s8)previous + 1 < cursor->count ? (s8)previous + 1 : (s8)previous;
                    cursor->cursor = value;
                    if ((u8)previous != (s8)selection->field22) {
                        func_0003fb94(&D_800EB1F0, 2);
                    }
                }
            }
        }
        break;
    }
    g_panel_list->fieldD4 = result;
    return result;
}
