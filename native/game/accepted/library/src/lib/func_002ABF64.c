#include "game/battle_record_flag.h"
#include "game/battle_scene.h"
#include "game/cutscene_scene.h"

typedef struct QueryActor {
    u8 pad000[0x147];
    u8 battle_roster_index;
} QueryActor;

/* Read the battle-side code for the roster entry referenced by this scene body. */
s32 func_002ABF64(s32 body_slot)
{
    QueryActor *scene_body = (QueryActor *)g_cutscene_scene_manager->actors[body_slot];
    u8 battle_roster_index;

    if (scene_body == 0 || (battle_roster_index = scene_body->battle_roster_index) == 0xFF) {
        return 0;
    }

    if (battle_actor_is_side_one(&g_battle_scene_context->roster[battle_roster_index]) == 0) {
        return 1;
    }
    return 2;
}
