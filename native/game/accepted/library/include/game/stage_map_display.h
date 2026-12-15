#ifndef OB64_GAME_STAGE_MAP_DISPLAY_H
#define OB64_GAME_STAGE_MAP_DISPLAY_H

#include "game/camera_f63_view.h"

void stage_map_update_cursor_input(float speed);
void stage_map_update_and_draw_timed_indicator(void);
void func_001361FC(int first, int second);

int func_000f7604(int map, void *view, float x, float y, float *point);

#endif
