#include "game/cold_boot_task.h"
#include "common/bcopy.h"
#include "game/effect_math_e04.h"
#include "game/battle_roster_record.h"
#include "game/class_field_lookups.h"

float func_00201670(int sourceArt, int ownerContext);
float func_0002d3b0(float slope);
double cos(double angle);
double sin(double angle);
void *resource_alloc(unsigned int bytes);
void memset_00023780(void *destination, int bytes);
extern float D_801EFCD8[3], D_801EFCE4[3], D_801EFCF0[7], D_801EFD0C[7];

void func_0023B6C4(TerminalMotionState *state, int x, int z)
{
    float dx;
    float dz;
    float speed;
    float angle;
    float incrementX;
    float incrementZ;
    int duration;
    int count;
    int i;

    state->destinationX = (float)x;
    state->destinationZ = (float)z;
    dx = (float)(int)((unsigned int)x - state->currentX);
    dz = (float)(int)((unsigned int)z - state->currentZ);
    speed = func_00201670(state->actor->primary_class_id.word, state->actor->secondary_class_id.word);
    incrementX = dx;
    if (dx != 0.0f) {
        angle = func_0002d3b0(dz / dx);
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

    if (class_get_movement_type(state->actor->primary_class_id.word & 0xFF,
                     state->actor->secondary_class_id.word & 0xFF) == 1) {
        duration = func_00222190(state->actor,
            state->currentX, state->currentZ, x, z);
        duration++;
        state->profile = resource_alloc(0x84);
        memset_00023780(state->profile, 0x84);
        if (battle_actor_secondary_class_is_71_or_72(state->actor)) {
            count = 3;
            bcopy(D_801EFCD8, state->profile->first, sizeof(D_801EFCD8));
            duration -= 15;
            bcopy(D_801EFCE4, state->profile->second, sizeof(D_801EFCE4));
        } else {
            count = 7;
            bcopy(D_801EFCF0, state->profile->first, sizeof(D_801EFCF0));
            bcopy(D_801EFD0C, state->profile->second, sizeof(D_801EFD0C));
        }
        for (i = 0; i < count; i++) {
            state->profile->first[i] *= (float)duration;
        }
        state->profile->index = 0;
        state->profile->count = count;
        state->profile->duration = duration;
        func_0026C9CC(state->profile->count, state->profile->first,
                     state->profile->second, state->profile->output);
    }
}
