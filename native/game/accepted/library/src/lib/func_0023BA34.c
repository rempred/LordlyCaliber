#include "game/cold_boot_task.h"
#include "common/bcopy.h"
#include "game/effect_math_e04.h"
#include "game/battle_roster_record.h"

typedef struct MotionTriplet {
    float values[3];
} MotionTriplet;
extern const MotionTriplet D_801F0470, D_801F047C;

float func_00201670(int, int);
unsigned char func_00201838(int, int);
unsigned char func_002018A0(int, int);
float func_0002d3e0(float, float);
double sin(double);
double cos(double);
float vec3_distance(const float *, const float *);
void *resource_alloc(unsigned int);
void memset_00023780(void *, int);

static inline float travel_steps(BattleRosterRecord *owner, BattleRosterRecord *target, int startX,
                                 int startZ)
{
    MotionTriplet origin, destination;
    int endX = target->world_x, endZ = target->world_z;
    unsigned char sourceRadius =
        func_00201838(owner->primary_class_id.word, owner->secondary_class_id.word);
    unsigned char targetRadius =
        func_002018A0(target->primary_class_id.word, target->secondary_class_id.word);
    int adjustment = (int)sourceRadius + (int)targetRadius;
    float distance;
    origin.values[0] = startX;
    origin.values[1] = 0.0f;
    origin.values[2] = startZ;
    destination.values[0] = endX;
    destination.values[1] = 0.0f;
    destination.values[2] = endZ;
    distance = vec3_distance(origin.values, destination.values);
    distance -= (float)adjustment;
    return distance / func_00201670(owner->primary_class_id.word, owner->secondary_class_id.word);
}

void func_0023BA34(TerminalMotionState *state, BattleRosterRecord *target)
{
    BattleRosterRecord *actor = state->actor;
    int x = state->currentX;
    int z = state->currentZ;
    float dx, dz, angle, speed, incrementX, incrementZ;

    int duration, steps;
    unsigned int i;

    state->destinationX = (float)(int)target->world_x;
    state->destinationZ = (float)(int)target->world_z;
    dx = (float)(int)(target->world_x - x);
    dz = (float)(int)(target->world_z - z);
    speed = 2.0f * func_00201670(actor->primary_class_id.word, actor->secondary_class_id.word);
    incrementX = dx;
    if (dx != 0.0f) {
        angle = func_0002d3e0(dz, dx);
        incrementX = cos(angle) * speed > 0.0 ? cos(angle) * speed : -(cos(angle) * speed);
        incrementZ = sin(angle) * speed > 0.0 ? sin(angle) * speed : -(sin(angle) * speed);
    } else {
        incrementZ = speed;
    }
    state->incrementX = incrementX;
    state->incrementZ = incrementZ;
    if (dx < 0.0f)
        state->incrementX = -state->incrementX;
    if (dz < 0.0f)
        state->incrementZ = -state->incrementZ;
    state->phaseX = 0.0f;
    state->phaseZ = 0.0f;
    state->startX = state->currentX;
    state->startZ = state->currentZ;
    steps = travel_steps(state->actor, target, state->currentX, state->currentZ);
    {
        MotionTriplet origin = D_801F0470;
        MotionTriplet destination = D_801F047C;
        duration = steps / 2;
        duration++;
        state->profile = resource_alloc(sizeof(*state->profile));
        memset_00023780(state->profile, sizeof(*state->profile));
        bcopy(&origin, state->profile->first, sizeof(origin));
        bcopy(&destination, state->profile->second, sizeof(destination));
    }
    for (i = 0; i < 3; i++)
        state->profile->first[i] *= (float)duration;
    state->profile->index = 0;
    state->profile->count = 3;
    state->profile->duration = duration;
    func_0026C9CC(state->profile->count, state->profile->first, state->profile->second,
                  state->profile->output);
}
