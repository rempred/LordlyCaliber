#ifndef OB64_GAME_SCENARIO_1A9290_H
#define OB64_GAME_SCENARIO_1A9290_H

struct Panel;

void scenario_load_item_description_rows(struct Panel *, int);
void scenario_draw_item_list_panel(struct Panel *, int);
void scenario_draw_item_details_panel(struct Panel *, int);
void scenario_draw_item_target_panel(struct Panel *, int);
void scenario_draw_item_result_icon(struct Panel *, int);
int scenario_select_and_mark_map_pickup(void);
void scenario_grant_map_pickup_and_start_camera(signed char);
void scenario_update_and_draw_map_pickup(void);
int scenario_update_item_withdrawal(int);
void func_001B0F78(void);
void scenario_update_inventory_item_use(void);
void scenario_draw_item_effects(void);
void scenario_advance_item_effects(void);
void scenario_init_item_effect_pair(unsigned short, int, int, int, unsigned char);

/* Address spellings retained by the existing caller relocations. */
void func_802174CC(struct Panel *, int);
void D_80217648(struct Panel *, int);
void D_80218400(struct Panel *, int);
void D_80218888(struct Panel *, int);
void func_8021CC68(void);
void func_8021CD60(void);
void func_8021D97C(void);
void func_8021DC08(unsigned short, int, int, int, unsigned char);

#endif
