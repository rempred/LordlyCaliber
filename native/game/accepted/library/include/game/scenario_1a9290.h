#ifndef OB64_GAME_SCENARIO_1A9290_H
#define OB64_GAME_SCENARIO_1A9290_H

#include "game/cutscene_panels.h"

void scenario_load_item_description_rows(Panel *window, s32 item);
void scenario_draw_item_list_panel(Panel *panel, s32 page);
void scenario_draw_item_details_panel(Panel *panel, s32 slot);
void scenario_draw_item_target_panel(Panel *panel, s32 page);
void scenario_draw_item_result_icon(struct Panel *, int);
int scenario_select_and_mark_map_pickup(void);
void scenario_grant_map_pickup_and_start_camera(signed char);
void scenario_update_and_draw_map_pickup(void);
int scenario_update_item_withdrawal(int);
void func_001B0F78(void);
void scenario_update_inventory_item_use(void);
void scenario_draw_item_effects(void);
void scenario_advance_item_effects(void);
void scenario_init_item_effect_pair(u16 item, s32 group, s32 value, s32 slot, u8 member);

#endif
