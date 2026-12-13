#ifndef OB64_GAME_COLD_BOOT_LOADER_PANELS_H
#define OB64_GAME_COLD_BOOT_LOADER_PANELS_H

#include "game/cutscene_panels.h"

void func_00054e24(s32 key, u16 kind, s16 x0, s16 y0, s16 x1, s16 y1,
                   s16 x2, s16 y2, s16 x3, s16 y3);
void world_map_draw_save_slots(Panel *panel, s32 index);
void world_map_draw_command_strip(Panel *panel, s32 index);
void world_map_draw_options(Panel *panel, s32 index);
void world_map_draw_goth_panel(Panel *panel, s32 index);
void world_map_draw_squad_list(Panel *panel, s32 index);

#endif
