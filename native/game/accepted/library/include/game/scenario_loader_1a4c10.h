#ifndef OB64_GAME_SCENARIO_LOADER_1A4C10_H
#define OB64_GAME_SCENARIO_LOADER_1A4C10_H

struct Panel;

void scenario_update_options_menu(void);
void scenario_draw_options_panel(struct Panel *panel, int page);
int scenario_is_legion_marker_option_available(void);
void func_001A59F0(void);
void scenario_update_legion_slot_order(void);
void scenario_swap_legion_squad_slots(void);
void scenario_draw_legion_slot_panel(struct Panel *panel, int page);
void scenario_draw_legion_slot_order(void);
void scenario_init_squad_leader_selection(void);
void scenario_update_squad_leader_selection(void);
void scenario_change_squad_leader(void);
void scenario_draw_squad_leader_candidate(struct Panel *panel, int page);

#endif
