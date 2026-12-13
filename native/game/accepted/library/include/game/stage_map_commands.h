#ifndef OB64_GAME_STAGE_MAP_COMMANDS_H
#define OB64_GAME_STAGE_MAP_COMMANDS_H

typedef struct { unsigned int w[0x30]; } Unit105;
void func_00105C78(Unit105 *unit);

int stage_map_update_unit_command_menu(void);
int func_801C8188(void);
int stage_map_handle_command_dialog_response(void);
int func_801CA010(void);
void stage_map_update_route_editor(void);
void func_801CAF68(void);

int func_801E5730(void *unit);
int func_801DCF90(void *unit);
#include "game/stage_map_dialog_calls.h"

#endif
