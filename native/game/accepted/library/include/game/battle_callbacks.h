#ifndef GAME_BATTLE_CALLBACKS_H
#define GAME_BATTLE_CALLBACKS_H

#include "common/types.h"
#include "game/battle_roster_types.h"

/* Prefix shared by the descriptor 10 callback dispatchers. */
typedef struct {
    s32 (*f0)(void);
    void (*f1)(s32 frame_address);
    void (*f2)(s32);
    void (*f3)(s16);
    void (*f4)(s16, s32);
    int (*f5)(BattleRosterRecord *actor);
} BattleCallbacks;

extern BattleCallbacks *D_801D0810;

/* Installed in the descriptor 10 child callback slot at +0x00. */
typedef int (*BattleChildCallback)(void *child);

int func_001F7148(void *child);
int func_001F7370(void *child);
int D_801B3EE0(void *child);
int func_001F89B4(void *child);
int func_001F7584(void *child);
int func_001F7828(void *child);

#endif
