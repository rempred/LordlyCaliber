#include "game/loader_scene.h"
#include "game/cutscene_panels.h"
#include "game/cutscene_scene.h"
#include "game/sound_channel.h"
extern SoundChannel D_800EB1F0;
extern u16 D_800C4B28;
void func_0003fb94(SoundChannel *channel, s32 id);
void func_00052284(Panel *panel);
s32 func_00055390(void);
Panel *func_00055308(void);

void func_002A6E50(void)
{
    Panel *panel = panel_list_get_tail();
    u8 index;
    if (!panel) return;
    g_panel_list->fieldD2 = 0;
    if (panel->field16 & 4) panel = func_0005526c(0x100);
    for (index = 0; index < 14; index++) {
        PanelSlot *found = g_cutscene_scene_manager->panel_slots[index];
        if (!found) continue;
        {
            PanelSlot *slot = found;
            if (panel->content->key != slot->key) continue;
            switch (slot->key & 0xFF) {
            case 0:
                slot->status = func_00055390();
                break;
            case 25: case 26: case 27: case 28: case 29: case 30: case 32:
                slot->status = func_002A68C0(panel, slot);
                break;
            case 33: {
                s32 status = -1;
                PanelContent *content = panel->content;
                switch (content->field5F0) {
                case 0:
                    if (panel->field18 == 0xFF && (D_800C4B28 & 0xFF3F)) {
                        func_0003fb94(&D_800EB1F0, 3);
                        status = 0;
                        content->field5F0 = 3;
                    }
                    break;
                case 3:
                    func_00052284(panel);
                    content->field5F0++;
                    break;
                }
                slot->status = status;
                break;
            }
            default:
                slot->status = func_002A6BE4(func_00055308());
                break;
            }
            func_0005a0f4();
            break;
        }
    }
    g_panel_list->fieldD2 = 1;
}
