#ifndef OB64_GAME_STAGE_MAP_DISPLAY_H
#define OB64_GAME_STAGE_MAP_DISPLAY_H

#include "game/camera_f63_view.h"

void stage_map_update_cursor_input(float speed);
void func_801BE4C0(float speed);
void stage_map_update_and_draw_timed_indicator(void);
void func_001361FC(int first, int second);
void func_801E1ABC(int first, int second);

int D_801AA8A4(int map, void *camera, float x, float y, float *out);
int func_801AA8A4(int map, void *camera, float x, float y, float *out);
int func_801AAE10(CamF63 *camera, float x, float y, float *out);

#endif
