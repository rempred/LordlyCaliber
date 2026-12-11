#include "game/cutscene_panels.h"

void func_00298914(s32 slot, s32 section)
{
    cutscene_panel_load_section(g_cutscene_scene_manager->panel_slots[slot]->panel, section + 13);
}
