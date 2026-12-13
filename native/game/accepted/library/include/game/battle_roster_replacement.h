#ifndef OB64_GAME_BATTLE_ROSTER_REPLACEMENT_H
#define OB64_GAME_BATTLE_ROSTER_REPLACEMENT_H

#include "game/battle_roster_types.h"

void *battle_roster_init_class_change_replacement(void *record, int new_class, int slot);
void func_00224AE0(BattleRosterRecord *actor);
void *func_00224D18(void *record, unsigned char *command);

#endif

