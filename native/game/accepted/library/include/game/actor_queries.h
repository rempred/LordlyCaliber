#ifndef OB64_GAME_ACTOR_QUERIES_H
#define OB64_GAME_ACTOR_QUERIES_H

#include "common/types.h"
#include "game/battle_scene.h"
#include "game/cutscene_scene.h"

typedef struct QueryActor {
    u8 pad000[0x147];
    u8 battle_roster_index;
} QueryActor;

s32 battle_actor_is_side_one(void *input);

#endif
