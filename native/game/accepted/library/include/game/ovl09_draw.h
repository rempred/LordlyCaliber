#ifndef OB64_GAME_OVL09_DRAW_H
#define OB64_GAME_OVL09_DRAW_H

struct Panel;
void stage_map_draw_message_panel(struct Panel *panel, int slot);

unsigned char stage_map_update_squad_summary_panels(int show, int unit);
unsigned char func_801FDA70(int show, int unit);
void stage_map_draw_player_squad_summary(struct Panel *panel, int slot);
void func_00150550(struct Panel *panel, int slot);
void stage_map_draw_legion_summary(struct Panel *panel, int slot);
void stage_map_draw_split_row_digits(int x, int y, unsigned int value, int digits);
void func_802004C4(int x, int y, unsigned int value, int digits);
void stage_map_draw_magnitude_digits(int x, int y, unsigned int value, int digits);
void func_8020E0F0(int x, int y, unsigned int value, int digits);
void stage_map_draw_icon_24(int x, int y);
unsigned short stage_map_count_soldier_hp_groups(unsigned char member);
void func_0015DF70(void);
void func_8020CE00(void);
void stage_map_draw_panel_border(int left, int top, int right, int bottom);
int stage_map_update_route_panel_markers(void *markers);
int func_8020E6C8(void *markers);
void stage_map_open_message_panel(int top, unsigned char first, unsigned char style);

#endif
