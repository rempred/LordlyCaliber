/*
 * Aim the child at the target's world position at twice the approach speed.
 * Scale the three time keys in D_801E6C30 to the shorter trip.
 */
#include "common/bcopy.h"
#include "game/effect_math_e04.h"
#include "game/battle_scene.h"

/* Each observed profile has at most seven entries in the 0x84 allocation. */
typedef struct TerminalProfile {
    int index;
    int count;
    int duration;
    float first[7];
    unsigned char gap28[0xC];
    float second[7];
    unsigned char gap50[0xC];
    float output[7];
    unsigned char gap78[0xC];
} TerminalProfile;

typedef struct TerminalMotionState {
    unsigned char prefix[0x1C];
    short currentX;
    short currentY;
    short currentZ;
    unsigned char gap22[0x1E];
    BattleRosterRecord *actor;
    unsigned char gap44[0x54];
    float destinationX;
    float destinationZ;
    float startX;
    float startZ;
    float phaseX;
    float phaseZ;
    float incrementX;
    float incrementZ;
    int wordB8;
    TerminalProfile *profile;
} TerminalMotionState;

float battle_art_get_movement_speed_0(int sourceArt, int ownerContext);
float func_0002d3e0(float z, float x);
double cos(double angle);
double sin(double angle);
void *resource_free(void *resource);
void *resource_alloc(unsigned int bytes);
typedef struct TerminalTriple { float values[3]; } TerminalTriple;
extern const TerminalTriple D_801E6C30;
extern const TerminalTriple D_801E6C3C;

#define SCENE_PROFILES ((TerminalProfile **)&g_battle_scene_context->field_00CC[0xB4])
#define SCENE_NEXT_PROFILE (g_battle_scene_context->field_00CC[0xDC])

void func_0021DCA4(TerminalMotionState *state, BattleRosterRecord *target)
{
    float dx;
    float dz;
    float speed;
    float angle;
    float incrementX;
    float incrementZ;
    int duration;
    int queryResult;
    unsigned char slot;

    unsigned int i;
    void *allocation;

    state->destinationX = (float)(int)target->world_x;
    state->destinationZ = (float)(int)target->world_z;
    dx = (float)(int)(target->world_x - state->currentX);
    dz = (float)(int)(target->world_z - state->currentZ);
    speed = battle_art_get_movement_speed_0(state->actor->primary_class_id.word, state->actor->secondary_class_id.word);
    speed += speed;
    incrementX = dx;
    if (dx != 0.0f) {
        angle = func_0002d3e0(dz, dx);
        /* Retain repeated retail calls and narrow the double conditional. */
        incrementX = (float)((cos((double)angle) * (double)speed > 0.0)
            ? cos((double)angle) * (double)speed
            : -(cos((double)angle) * (double)speed));
        incrementZ = (float)((sin((double)angle) * (double)speed > 0.0)
            ? sin((double)angle) * (double)speed
            : -(sin((double)angle) * (double)speed));
    } else {
        incrementZ = speed;
    }
    state->incrementX = incrementX;
    state->incrementZ = incrementZ;
    if (dx < 0.0f) {
        state->incrementX = -state->incrementX;
    }
    if (dz < 0.0f) {
        state->incrementZ = -state->incrementZ;
    }
    state->phaseX = 0.0f;
    state->phaseZ = 0.0f;
    state->startX = (float)state->currentX;
    state->startZ = (float)state->currentZ;

    queryResult = battle_actor_compute_target_approach_time(state->actor,
        target, state->currentX, state->currentZ);
    {
        TerminalTriple first = D_801E6C30;
        TerminalTriple second = D_801E6C3C;

        duration = queryResult / 2;
        duration++;
        slot = SCENE_NEXT_PROFILE % 10;
        if (SCENE_PROFILES[slot] != 0) {
            resource_free((unsigned char *)SCENE_PROFILES[slot]);
        }
        allocation = resource_alloc(0x84);
        SCENE_PROFILES[slot] = allocation;
        bzero(allocation, 0x84);
        SCENE_NEXT_PROFILE++;
        state->profile = SCENE_PROFILES[slot];
        bcopy(first.values, state->profile->first, 0xC);
        bcopy(second.values, state->profile->second, 0xC);
        for (i = 0; i < 3u; i++) {
            state->profile->first[i] *= (float)duration;
        }
        state->profile->index = 0;
        state->profile->count = 3;
        state->profile->duration = duration;
        func_0026C9CC(state->profile->count, state->profile->first,
                     state->profile->second, state->profile->output);
    }
}
