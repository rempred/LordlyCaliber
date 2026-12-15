#ifndef OB64_GAME_STAGE_MAP_COMMANDS_H
#define OB64_GAME_STAGE_MAP_COMMANDS_H

#include "common/types.h"
#include "game/stage_map_dialog_calls.h"

typedef struct { unsigned int w[0x30]; } Unit105;
void func_00105C78(Unit105 *unit);

s32 stage_map_update_unit_command_menu(void);
s32 stage_map_handle_command_dialog_response(void);
void stage_map_update_route_editor(void);

s32 func_00139E70(void *unit_data);
s32 func_001316D0(void *unit);

#endif
