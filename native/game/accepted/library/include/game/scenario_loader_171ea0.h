#ifndef OB64_GAME_SCENARIO_LOADER_171EA0_H
#define OB64_GAME_SCENARIO_LOADER_171EA0_H

struct Panel;

void stage_site_draw_panel_label(struct Panel *panel, int index);
void stage_site_draw_panel_image(struct Panel *panel, int index);
void func_00173D50(void);
void stage_map_restart_site_overview(int mode);
void stage_map_update_site_overview(void);
void stage_map_draw_overview_texture_rect(int x0, int y0, int x1, int y1, int texel);
void stage_map_draw_site_overview_strips(void);
void stage_map_reset_site_overview_delay(void);
int stage_map_step_site_overview_delay(void);
void stage_map_get_site_overview_target(float *position);
void stage_map_show_site_overview_message(void);

#endif
