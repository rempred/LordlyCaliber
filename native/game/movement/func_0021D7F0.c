#include "movement_config.h"
extern int lc_movement_kind(unsigned int);
extern int lc_movement_rule(unsigned int, unsigned int);
extern int lc_movement_profile_selector(unsigned int, int);
extern unsigned char lc_movement_raw(int, int);
extern float lc_movement_factor(unsigned int, float, int);
#include "common/bcopy.h"
#include "game/effect_math_e04.h"
#include "game/battle_scene.h"
#include "game/class_field_lookups.h"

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
void memset_00023780(void *destination, int bytes);
/* Bounded views into the existing assembly-owned data_00228d90 and
 * float_00228f94 bytes. The first view crosses their labels; none emits data. */
extern float D_801E5CC0[5];
extern float D_801E5CD4[5];
extern float D_801E5CE8[7];
extern float D_801E5D04[7];
extern float D_801E5D20[7];
extern float D_801E5D3C[7];
extern float D_801E5D58[3];
extern float D_801E5D64[3];

#define SCENE_PROFILES ((TerminalProfile **)&g_battle_scene_context->field_00CC[0xB4])
#define SCENE_NEXT_PROFILE (g_battle_scene_context->field_00CC[0xDC])

void func_0021D7F0(TerminalMotionState *state, int x, int z)
{
    float dx;
    float dz;
    float speed;
    float angle;
    float incrementX;
    float incrementZ;
    int duration;
    unsigned char slot;
    int count;
    int selector;
    int i;
    void *allocation;

    state->destinationX = (float)x;
    state->destinationZ = (float)z;
    dx = (float)(int)((unsigned int)x - state->currentX);
    dz = (float)(int)((unsigned int)z - state->currentZ);
    speed = battle_art_get_movement_speed_0(state->actor->primary_class_id.word, state->actor->secondary_class_id.word);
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

    if (class_get_movement_type(state->actor->primary_class_id.word & 0xFF,
                     state->actor->secondary_class_id.word & 0xFF) == 1) {
        duration = battle_actor_compute_approach_time(state->actor,
            state->currentX, state->currentZ, x, z);
        /* Combining this increment with the call adds a saved GPR in GCC. */
        duration++;
        slot = SCENE_NEXT_PROFILE % 10;
        count = 0;
        if (SCENE_PROFILES[slot] != 0) {
            resource_free((unsigned char *)SCENE_PROFILES[slot]);
        }
        allocation = resource_alloc(0x84);
        SCENE_PROFILES[slot] = allocation;
        memset_00023780(allocation, 0x84);
        SCENE_NEXT_PROFILE++;
        state->profile = SCENE_PROFILES[slot];

        selector = lc_movement_profile_selector(lc_movement_raw(state->actor->primary_class_id.word, state->actor->secondary_class_id.word), state->actor->secondary_class_id.word);
        /* Preserve the retail predicate groups with the pinned compiler. */
        if (selector == 0x4A) {
            count = 5;
            memcpy(D_801E5CC0, state->profile->first, 0x14);
            memcpy(D_801E5CD4, state->profile->second, 0x14);
        } else if (selector == 0x49) {
            count = 7;
            memcpy(D_801E5CE8, state->profile->first, 0x1C);
            memcpy(D_801E5D04, state->profile->second, 0x1C);
        } else if ((unsigned int)selector - 0x24u < 2u ||
                   (unsigned int)selector - 0x27u < 2u ||
                   ((selector == 0x29) | (selector == 0x45)) ||
                   ((selector == 0x46) | (selector == 0x79))) {
            count = 7;
            memcpy(D_801E5D20, state->profile->first, 0x1C);
            memcpy(D_801E5D3C, state->profile->second, 0x1C);
        } else if (selector == 0x47 || selector == 0x48) {
            count = 3;
            memcpy(D_801E5D58, state->profile->first, 0xC);
            memcpy(D_801E5D64, state->profile->second, 0xC);
            duration -= 15;
        }
        /* The index-based entry test retains the compiler's eight-byte home;
         * a guarded do-while performs the work with a shorter, nonretail frame. */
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
