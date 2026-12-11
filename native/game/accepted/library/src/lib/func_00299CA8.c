struct Panel;
#include "game/cutscene_panels.h"

extern void func_00052284(struct Panel *);

void func_00299CA8(u8 slot, s32 mode)
{
    PanelSlot *record = g_cutscene_scene_manager->panel_slots[slot];
    if (record != 0) {
        Panel *panel = record->panel;
        if (cutscene_panel_get_status(slot) >= -4) {
            /* Both modes update the content captured before the transition call. */
            PanelContent *content = panel->content;
            if (content->field5F0 != 3) {
                if ((u8)mode == 0) {
                    func_00052284(panel);
                } else {
                    panel_destroy(panel);
                }
                content->field5F0 = 3;
            }
        }
    }
}
