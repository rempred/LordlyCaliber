#ifndef OB64_GAME_ACTOR_QUERIES_H
#define OB64_GAME_ACTOR_QUERIES_H

#include "common/types.h"

typedef struct QueryActor {
    u8 pad000[0x147];
    u8 battle_roster_index;
} QueryActor;

typedef struct QueryScene {
    u8 pad00[0x18];
    QueryActor *actors[28];
} QueryScene;

typedef struct ActorInput {
    u8 pad00[0x34];
    u8 alignment;
    u8 pad35[0x13];
    s32 primary_class_id;
    u8 pad4C[0xAA];
    u8 member_index;
    u8 padF7;
} ActorInput;

typedef struct QueryResident {
    u8 pad000[0x1C4];
    ActorInput roster[20];
} QueryResident;

extern QueryScene *g_cutscene_scene_manager;
extern QueryResident *g_battle_scene_context;

s32 battle_actor_is_side_one(void *input);

#endif
