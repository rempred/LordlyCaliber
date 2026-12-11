#include "game/battle_record_flag.h"
#include "game/battle_scene.h"
#include "game/cutscene_scene.h"
#include "game/loader_scene.h"

typedef float f32;

/* Partial views of the coordinate source and scene actor. */
typedef struct BodySource {
    u8 pad00[0x28];
    s16 x, y, z;
} BodySource;

typedef struct BodyActor BodyActor;

extern void *resource_alloc(u32 bytes);
extern s32 func_0020C120(void *unit);
extern s32 func_002A9364(s32 slot, s32 sourceArt, s32 ownerContext, s32 animation,
                        s32 arg5, s32 arg6, u8 keep145, u8 keepUnit);

void func_002ACFD8(s32 mode)
{
    u8 *states;
    s32 i;
    s32 filter;
    BodyActor *actor;
    BattleRosterRecord *unit;
    BodySource *source;
    s32 isLeader;
    s32 animation;

    /* KMC schedules this global load into the two-word entry preamble. */
    states = g_cutscene_scene_manager->states;
    if (states == 0) {
        u8 n;

        states = resource_alloc(0x1D);
        g_cutscene_scene_manager->states = states;
        for (n = 0; n < 0x1C; n++) {
            states[n] = 4;
        }
    }
    states[0x1C] = 0;
    filter = mode % 3;

    for (i = 0; i < 0x1C; i++) {
        actor = (BodyActor *)g_cutscene_scene_manager->actors[i];
        if (actor == 0) {
            continue;
        }
        if (actor->unitIndex == 0xFF) {
            continue;
        }
        unit = &g_battle_scene_context->roster[actor->unitIndex];
        isLeader = battle_actor_is_side_one(unit) != 0;
        if (mode < 3) {
            if (isLeader == 0) {
                continue;
            }
        } else if (isLeader == 1) {
            continue;
        }
        if (filter == 1) {
            if (battle_actor_has_flag_9(unit) == 0) {
                continue;
            }
        } else if (filter == 2 && battle_actor_has_flag_9(unit) != 0) {
            continue;
        }
        source = unit->primary_children[actor->sourceIndex];
        if ((s16)func_002A0A68(actor, actor->x, actor->z, source->x, source->z) == 3) {
            continue;
        }

        if (func_0020C120(unit) == 1) {
            animation = (actor->sourceIndex == 1 ? 0x3B : 0) | 9;
        } else {
            animation = 9;
        }
        func_002A9364(i, unit->primary_class_id.word, unit->secondary_class_id.word, animation, isLeader, isLeader, 0, 1);
        states[i] = 1;
    }
}
