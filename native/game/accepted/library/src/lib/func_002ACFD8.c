#include "game/loader_scene.h"
#include "game/battle_record_flag.h"

typedef unsigned char u8;
typedef signed short s16;
typedef signed int s32;
typedef unsigned int u32;
typedef float f32;

/* Partial views of the deployed row, its coordinate sources and scene actor. */
typedef struct BodySource {
    u8 pad00[0x28];
    s16 x, y, z;
} BodySource;

typedef struct BodyUnit {
    BodySource *sources[3];
    u8 pad0C[0x3C];
    s32 sourceArt;
    s32 ownerContext;
    u8 pad50[0xA8];
} BodyUnit;

typedef struct BodyActor BodyActor;

typedef struct BodyScene {
    u8 pad0000[0x18];
    BodyActor *actors[28];
    u8 pad0088[0x1C20];
    u8 *states;
} BodyScene;

typedef struct BodyResident {
    u8 pad000[0x1C4];
    /* The actor supplies the row index. This trailing view supplies its stride. */
    BodyUnit units[0];
} BodyResident;

extern BodyScene *g_cutscene_scene_manager;
extern BodyResident *g_battle_scene_context;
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
    BodyUnit *unit;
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
        actor = g_cutscene_scene_manager->actors[i];
        if (actor == 0) {
            continue;
        }
        if (actor->unitIndex == 0xFF) {
            continue;
        }
        unit = &g_battle_scene_context->units[actor->unitIndex];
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
        source = unit->sources[actor->sourceIndex];
        if ((s16)func_002A0A68(actor, actor->x, actor->z, source->x, source->z) == 3) {
            continue;
        }

        if (func_0020C120(unit) == 1) {
            animation = (actor->sourceIndex == 1 ? 0x3B : 0) | 9;
        } else {
            animation = 9;
        }
        func_002A9364(i, unit->sourceArt, unit->ownerContext, animation, isLeader, isLeader, 0, 1);
        states[i] = 1;
    }
}
