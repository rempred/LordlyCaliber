#include "game/battle_scene.h"

/* Return the scene roster index for the supplied actor, or -1. */
s32 battle_roster_find_actor_index(void *actor) {
    s32 actor_index;
    BattleSceneContext *scene;
    if (actor == ((void *)0)) {
        return -1;
    }
    scene = g_battle_scene_context;
    for (actor_index = 0; actor_index < 20; actor_index++) {
        if (&scene->roster[actor_index] == actor) {
            return actor_index;
        }
    }
    return -1;
}
