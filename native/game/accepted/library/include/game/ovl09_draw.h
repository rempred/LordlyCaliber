#ifndef OB64_GAME_OVL09_DRAW_H
#define OB64_GAME_OVL09_DRAW_H

#include "common/types.h"

struct Panel;
void stage_map_draw_message_panel(struct Panel *panel, int slot);

u8 stage_map_update_squad_summary_panels(s32 show, s32 unit);
void stage_map_draw_player_squad_summary(struct Panel *panel, int slot);
void func_00150550(struct Panel *panel, int slot);
void stage_map_draw_legion_summary(struct Panel *panel, int slot);
void stage_map_draw_split_row_digits(int left, int y, unsigned int value, int digits);
void stage_map_draw_magnitude_digits(s32 x, s32 y, u32 value, s32 digits);
void stage_map_draw_icon_24(int x, int y);
unsigned short stage_map_count_soldier_hp_groups(unsigned char member);
void func_0015DF70(void);
void stage_map_draw_panel_border(int left, int top, int right, int bottom);
s32 stage_map_update_route_panel_markers(void *buffer);
void stage_map_open_message_panel(int top, unsigned char first, unsigned char style);

#endif
