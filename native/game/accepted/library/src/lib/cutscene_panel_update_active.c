#include "game/cutscene_panels.h"

extern u16 D_800E8100;
extern void *D_8018F1A4;

extern Panel *panel_list_get_tail(void);
extern Panel *func_0005526c(u16);
extern s32 func_00055390(void);
extern void func_0005a0f4(void);
extern s32 func_00298948(Panel *);
extern s32 func_00298B70(Panel *, PanelSlot *);
extern s32 cutscene_panel_commit_selection(Panel *);
extern s32 func_002993EC(void);
extern s32 func_00283DF0(void);
extern s16 func_002953E0(s32);
typedef struct {
    u8 unk00[2];
    u16 hi;
    u8 mid;
    u8 lo;
} TimeStamp;
extern TimeStamp *func_0028ab74(u8);
extern void func_80093380(void *, u32);
#include "game/boot_memory_copy.h"

void cutscene_panel_update_active(void)
{
    Panel *panel;
    u8 slot;
    PanelContent *content;
    PanelSlot *record;
    s32 result;

    panel = panel_list_get_tail();
    if (panel == 0) {
        return;
    }

    g_panel_list->fieldD2 = 0;
    if (panel->field16 & 4) {
        panel = func_0005526c(0x100);
    }
    slot = 0;
    do {
        PanelSlot *found = g_cutscene_scene_manager->panel_slots[slot];
        if (found != 0 && (content = panel->content) != 0) {
            record = found;
            if (content->key != record->key) {
                ++slot;
                continue;
            }
            switch ((u8)content->key) {
            case 4:
                g_cutscene_panel_params->field65 = 0;
                record->status = func_00298948(panel);
                break;
            case 6: {
                PanelParameters *params;
                record->status = func_00298B70(panel, g_cutscene_scene_manager->panel_slots[slot]);
                content = panel->content;
                params = g_cutscene_panel_params;
                params->field1A = content->field5FC;
                params->field20 = content->field5F1;
                break;
            }
            case 11: {
                PanelParameters *params;
                record->status = func_00298B70(panel, g_cutscene_scene_manager->panel_slots[slot]);
                content = panel->content;
                g_cutscene_panel_params->field67 = ((u8 *)record->field10)[content->field5FC];
                params = g_cutscene_panel_params;
                params->field1A = content->field5FC;
                params->field20 = content->field5F1;
                func_80093380(params->field24, sizeof(params->field24));
                memcpy_aligned(g_cutscene_panel_params->field24, ((const u8 **)record->field04)[content->field5FC], 0x3F);
                break;
            }
            case 8:
            case 10: {
                PanelPositionState *state = g_cutscene_panel_position_state;
                s32 status = -1;
                if (state->field23C == 0) {
                    record->status = cutscene_panel_commit_selection(panel);
                } else {
                    s16 position = panel->field18;
                    if (position < 0xDF) {
                        panel->field18 = position + 0x20;
                        result = -1;
                        goto storeStatus;
                    }
                    {
                        u16 buttons = D_800E8100;
                        if (buttons & 0x8000) {
                            status = 0;
                        } else if ((buttons & 0x4000) || state->field23E != state->field23D) {
                            status = cutscene_panel_commit_selection(panel);
                        }
                    }
                    result = status;
                    goto storeStatus;
                }
                break;
            }
            case 9: {
                s32 status = -1;
                if (D_800E8100 & 0xC000) {
                    status = -(panel->field18 != 0xFF);
                }
                record->status = status;
                break;
            }
            case 16: {
                PanelParameters *params;
                record->status = func_00298B70(panel, g_cutscene_scene_manager->panel_slots[slot]);
                content = panel->content;
                params = g_cutscene_panel_params;
                params->field1C = content->field5FC;
                params->field22 = content->field5F1;
                if (record->status >= 0) {
                    u8 index = func_0028ab74((u8)func_002953E0(content->field5FC))->unk00[0];
                    func_80093380(g_cutscene_panel_params->field24, sizeof(params->field24));
                    memcpy_aligned(g_cutscene_panel_params->field24, ((const u8 **)record->field04)[index], 0x3F);
                }
                break;
            }
            case 18:
                if (D_8018F1A4 == 0 && (u8)func_00283DF0() != 1) {
                    record->status = func_002993EC();
                }
                break;
            case 5:
            case 13:
            case 14:
            case 15:
            case 17:
            case 24:
                break;
            default:
                result = func_00055390();
            storeStatus:
                record->status = result;
                break;
            }
            func_0005a0f4();
            break;
        }
        ++slot;
    } while (slot < 14);
    g_panel_list->fieldD2 = 1;
}
