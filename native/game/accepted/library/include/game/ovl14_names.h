#ifndef OB64_GAME_OVL14_NAMES_H
#define OB64_GAME_OVL14_NAMES_H

#include "common/types.h"

extern s8 g_player_character_records[][0x38];
extern u8 D_8022A921[][2];
extern s8 *D_8022A8C8[];
void memset_00023780(void *buffer, int bytes);
s8 *strcpy_0002c950(s8 *destination, s8 *source);
void strcat_0002ca20(void *destination, void *source);

#endif
