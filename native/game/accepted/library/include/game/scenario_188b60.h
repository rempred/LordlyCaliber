#ifndef OB64_GAME_SCENARIO_188B60_H
#define OB64_GAME_SCENARIO_188B60_H

#include "game/cutscene_panels.h"

void stage_map_copy_member_palette(const u16 *source, u16 *dest);
void stage_map_init_site_legion_editor(s32 *list);
void stage_map_update_site_legion_editor(void);
void stage_map_apply_legion_slot_edit(void);
void stage_map_draw_legion_candidate_list(Panel *panel, s32 slot);

#endif
