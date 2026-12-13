#ifndef OB64_GAME_SCENARIO_18F100_PANELS_H
#define OB64_GAME_SCENARIO_18F100_PANELS_H
#include "game/cutscene_panels.h"
#include "game/rect_0015f964.h"

void func_0018FB30(Panel *panel, s32 page);
void scenario_draw_squad_strategy_menu(Panel *panel, s32 page);
void scenario_item_exchange_draw_squad_panel(Panel *panel, s32 page);
void scenario_item_exchange_draw_cursor_and_transfers(Panel *panel, s32 page);
void scenario_item_exchange_draw_partner_list(Panel *panel, s32 page);
void scenario_strategy_draw_header_strip(s32 x, s32 y, Panel *panel);
void scenario_strategy_draw_current_row_marker(s32 x, s32 y);

#endif
