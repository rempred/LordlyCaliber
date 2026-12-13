#ifndef OB64_GAME_STAGE_MAP_SELECTION_H
#define OB64_GAME_STAGE_MAP_SELECTION_H

#include "game/stage_map_site.h"
#include "game/stage_map_camera.h"

int func_00139E70(void *unit);
int func_801E5730(void *unit);

void stage_map_save_unit_for_waypoint_edit(void *unit);
void map_unit_clear_squad_deployed_flag(void *unit);
void func_801D51D8(void *unit);
int *stage_map_expand_and_sort_unit_list(int *indices, int mode);

#endif
