#ifndef OB64_GAME_STAGE_MAP_COMMANDS_H
#define OB64_GAME_STAGE_MAP_COMMANDS_H

typedef struct { unsigned int w[0x30]; } Unit105;
void func_00105C78(Unit105 *unit);

int func_0011C8C8(void);
int func_801C8188(void);
int func_0011E750(void);
int func_801CA010(void);
void func_0011F6A8(void);
void func_801CAF68(void);

int func_801E5730(void *unit);
int func_801DCF90(void *unit);
#include "game/stage_map_dialog_calls.h"

#endif
