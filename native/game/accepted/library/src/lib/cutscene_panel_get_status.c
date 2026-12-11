#include "game/cutscene_panels.h"


s32 cutscene_panel_get_status(s32 slot)
{
    PanelSlot *record = g_cutscene_scene_manager->panel_slots[slot];
    Panel *panel;
    u8 found = 0;

    if (record == 0) {
        return -5;
    }
    panel = g_panel_list->link04;
    while (panel != 0) {
        PanelContent *content = panel->content;
        if (content != 0 && content->key == record->key) {
            found = 1;
            break;
        }
        panel = panel->link04;
    }
    if (found != 0) {
        return record->status;
    }
    return -6;
}
