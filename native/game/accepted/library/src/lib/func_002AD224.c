#include "game/battle_scene.h"
#include "game/cutscene_scene.h"

typedef float f32;

typedef struct BodyActor {
    u8 pad000[0xE4];
    s32 slot;
    u8 pad0E8[0x34];
    f32 x, y, z;
    u8 pad128[0x10];
    s16 animation;
    u8 pad13A[0xD];
    u8 unitIndex;
    u8 pad148;
    u8 sourceIndex;
} BodyActor;

extern void *resource_free(void *pointer);
extern s32 func_0020C120(void *unit);
extern s32 func_002A98C4(s32 slot);
extern s32 cutscene_actor_get_motion_remaining(s32 slot);
struct BodyUnit;
extern s32 func_002AB0F8(BodyActor *actor, struct BodyUnit *unit);
extern s32 func_002A9364(s32 slot, s32 sourceArt, s32 ownerContext, s32 animation,
                        s32 arg5, s32 arg6, u8 keep145, u8 keepUnit);

void func_002AD224(void)
{
    u8 *initialStates;
    u8 *states;
    u8 anyActive;
    s16 i;
    s32 slot;
    u8 *state;
    BodyActor *actor;
    BattleRosterRecord *unit;
    s16 animation;

    /* Keep the initial null check separate from the loop's state pointer. */
    initialStates = g_cutscene_scene_manager->states;
    anyActive = 0;
    if (initialStates == 0) {
        return;
    }

    states = initialStates;
    for (i = 0; i < 0x1C; i++) {
        slot = i;
        state = &states[slot];
        if (*state == 4) {
            continue;
        }
        actor = (BodyActor *)g_cutscene_scene_manager->actors[slot];
        anyActive = 1;
        animation = 0;
        unit = &g_battle_scene_context->roster[actor->unitIndex];
        if (func_0020C120(unit) == 1) {
            animation = actor->sourceIndex == 1 ? 0x32 : 0;
        }
        /* Keep both refresh paths explicit for KMC's common-tail merge.
         * The extra animation offset belongs only to state 2. */
        switch (*state) {
            case 5:
                if (func_002A98C4(slot) != 0) {
                    continue;
                }
                func_002A9364(slot, -1, -1, animation, -1, -1, 0, 1);
                *state = 4;
                break;
            case 1:
                if (func_002A98C4(slot) == 0) {
                    *state = 2;
                    func_002AB0F8(actor, (struct BodyUnit *)unit);
                }
                break;
            case 2:
                if (cutscene_actor_get_motion_remaining(slot) != 0) {
                    continue;
                }
                if (states[0x1C] == 0) {
                    animation += 8;
                }
                func_002A9364(slot, -1, -1, animation, -1, -1, 0, 1);
                *state = 4;
                break;
        }
    }
    if (!anyActive) {
        resource_free(states);
        g_cutscene_scene_manager->states = 0;
    }
}
