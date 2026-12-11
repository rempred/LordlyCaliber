#include "game/battle_record_flag.h"
#include "game/battle_scene.h"
#include "game/cutscene_scene.h"

typedef struct BodyActor {
    u8 pad000[0xE4];
    s32 slot;
    u8 pad0E8[0x50];
    s16 animation;
    u8 pad13A[0xD];
    u8 unitIndex;
} BodyActor;

extern s32 func_0020C120(void *unit);

void func_002AB574(void)
{
    s32 i;
    BodyActor *actor;
    BattleRosterRecord *unit;

    for (i = 0; i < 0x1C; i++) {
        actor = (BodyActor *)g_cutscene_scene_manager->actors[i];
        if (actor == 0) {
            continue;
        }
        unit = &g_battle_scene_context->roster[actor->unitIndex];
        if (func_0020C120(unit) == 1 && actor->animation >= 0x32) {
            continue;
        }
        if (battle_actor_has_flag_9(unit) == 0) {
            continue;
        }

        /* Keep temporaries local to each swap for KMC register allocation. */
        if (battle_actor_is_side_one(unit) != 0) {
            CutsceneSceneManager *scene;
            s32 slot;
            BodyActor *moving;
            BodyActor *displaced;

            if (i == 1) {
                continue;
            }
            scene = g_cutscene_scene_manager;
            slot = (u8)i;
            moving = (BodyActor *)scene->actors[slot];
            displaced = (BodyActor *)scene->actors[1];
            scene->actors[1] = moving;
            scene->actors[slot] = displaced;
            if (displaced != 0) {
                displaced->slot = slot;
            }
            if (moving != 0) {
                moving->slot = 1;
            }
        } else {
            CutsceneSceneManager *scene;
            s32 slot;
            BodyActor *moving;
            BodyActor *displaced;

            if (i == 0) {
                continue;
            }
            scene = g_cutscene_scene_manager;
            slot = (u8)i;
            moving = (BodyActor *)scene->actors[slot];
            displaced = (BodyActor *)scene->actors[0];
            scene->actors[0] = moving;
            scene->actors[slot] = displaced;
            if (displaced != 0) {
                displaced->slot = slot;
            }
            if (moving != 0) {
                moving->slot = 0;
            }
        }
    }
}
