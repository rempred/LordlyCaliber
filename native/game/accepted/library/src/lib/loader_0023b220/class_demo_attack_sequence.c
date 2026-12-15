/*
 * Stage an attack between the class demo's two battle actors.
 * Select the class action, move child actors into range and time poses,
 * effects and target reactions through the Task23 callback.
 */
#include "common/bcopy.h"
#include "game/battle_callbacks.h"
#include "game/battle_roster_record.h"
#include "game/battle_scene.h"
#include "game/battle_scene_units.h"
#include "game/class_field_lookups.h"
#include "game/cold_boot_task.h"
#include "game/combat_selector.h"
#include "game/effect_math_e04.h"

typedef float f32;

typedef struct {
    u8 pad_00[0x80];
    s32 action, duration, wait, counter;
    u8 pad_90[0x14];
    u8 field_A4, field_A5, field_A6, field_A7;
    u8 pad_A8[0x28];
    u8 field_D0;
} MotionActor;

typedef struct MotionTriplet {
    float values[3];
} MotionTriplet;

typedef struct {
    BattleRosterRecord *actor, *target;
    u8 first[2], second[2], unused[4];
} ActorPair;

typedef struct {
    u8 action, classId, pose, delay;
} PoseEntry;

static PoseEntry D_801EFCD0[] = {
    { 23, 51, 40, 30 },
    { 24, 52, 40, 50 },
};
/* The three-float copy spans this zero (.data) and both values of D_801EFCDC (.rodata). */
static float s_first_profile_zero = 0.0f;

static const float D_801EFCDC[2] = { 0.5f, 1.0f };
static const float D_801EFCE4[3] = { 0.0f, 30.0f, 45.0f };
static const float D_801EFCF0[7] = { 0.0f, 1.0f / 6.0f, 1.0f / 3.0f, 0.5f, 2.0f / 3.0f, 5.0f / 6.0f, 1.0f };
static const float D_801EFD0C[7] = { 0.0f, 20.0f, 25.0f, 20.0f, 15.0f, 10.0f, 0.0f };
static const u8 pad_801EFD28[8] = { 0 };
extern const MotionTriplet D_801F0470;
extern const MotionTriplet D_801F047C;
extern u8 D_8018AA81[];

u8 *D_801F0564;
u8 *D_801F0568;

extern int D_801F0400;

float battle_art_get_movement_speed_0(int sourceArt, int ownerContext);
float func_0002d3b0(float slope);
double cos(double angle);
double sin(double angle);
void *resource_alloc(unsigned int bytes);
unsigned char battle_art_get_source_distance_adjustment(int, int);
unsigned char battle_art_get_target_distance_adjustment(int, int);
float func_0002d3e0(float, float);
float vec3_distance(const float *, const float *);
u16 battle_actor_find_weapon(void *object);
int class_get_row_attack_id(int, int, int);
int attack_get_category(int);
int equipment_get_element(int);
unsigned char attack_resolve_effective_category(unsigned char *, int, int, int, unsigned char, unsigned short, unsigned short, unsigned short, unsigned short);
s32 battle_attack_id_to_effect_id(u8 cls);
int battle_art_get_action_pose_selector(int, int, int, int);
void battle_call_callback_f4(short, int);
int battle_actor_secondary_class_is_10_25_or_123(void *);
int battle_evaluate_playback_length(void *, int, int *);
void func_0023B650(void *, short);
void func_0025FC94(int, u8 *, u8 *, u8 *);
void *resource_free(void *);

static s32 func_0023BE34(u8 *u);
static u8 func_0023BFE4(u8 *u);

int func_0023B680(int value) {
    int match = 0;

    if (((((unsigned int)(value - 0x20) < 2U) | (value == 0x22)) != 0) ||
        (((value == 0x23) | (value == 0x67)) != 0)) {
        match = 1;
    }
    return match;
}

void func_0023B6C4(TerminalMotionState *state, int x, int z)
{
    float dx;
    float dz;
    float movementSpeed;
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
    movementSpeed = battle_art_get_movement_speed_0(state->actor->primary_class_id.word, state->actor->secondary_class_id.word);
    incrementX = dx;
    if (dx != 0.0f) {
        angle = func_0002d3b0(dz / dx);
        /* Retain repeated retail calls and narrow the double conditional. */
        incrementX = (float)((cos((double)angle) * (double)movementSpeed > 0.0)
            ? cos((double)angle) * (double)movementSpeed
            : -(cos((double)angle) * (double)movementSpeed));
        incrementZ = (float)((sin((double)angle) * (double)movementSpeed > 0.0)
            ? sin((double)angle) * (double)movementSpeed
            : -(sin((double)angle) * (double)movementSpeed));
    } else {
        incrementZ = movementSpeed;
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
        duration++;
        state->profile = resource_alloc(sizeof(*state->profile));
        bzero(state->profile, sizeof(*state->profile));
        if (battle_actor_secondary_class_is_71_or_72(state->actor)) {
            count = 3;
            bcopy(&s_first_profile_zero, state->profile->first, 3 * sizeof(float));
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

static inline float travel_steps(BattleRosterRecord *owner, BattleRosterRecord *target, int startX,
                                 int startZ)
{
    MotionTriplet origin, destination;
    int endX = target->world_x, endZ = target->world_z;
    unsigned char sourceRadius =
        battle_art_get_source_distance_adjustment(owner->primary_class_id.word, owner->secondary_class_id.word);
    unsigned char targetRadius =
        battle_art_get_target_distance_adjustment(target->primary_class_id.word, target->secondary_class_id.word);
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
    return distance / battle_art_get_movement_speed_0(owner->primary_class_id.word, owner->secondary_class_id.word);
}

void func_0023BA34(TerminalMotionState *state, BattleRosterRecord *target)
{
    BattleRosterRecord *actor = state->actor;
    int x = state->currentX;
    int z = state->currentZ;
    float dx, dz, angle, movementSpeed, incrementX, incrementZ;

    int duration, steps;
    unsigned int i;

    state->destinationX = (float)(int)target->world_x;
    state->destinationZ = (float)(int)target->world_z;
    dx = (float)(int)(target->world_x - x);
    dz = (float)(int)(target->world_z - z);
    movementSpeed = 2.0f * battle_art_get_movement_speed_0(actor->primary_class_id.word, actor->secondary_class_id.word);
    incrementX = dx;
    if (dx != 0.0f) {
        angle = func_0002d3e0(dz, dx);
        incrementX = cos(angle) * movementSpeed > 0.0 ? cos(angle) * movementSpeed : -(cos(angle) * movementSpeed);
        incrementZ = sin(angle) * movementSpeed > 0.0 ? sin(angle) * movementSpeed : -(sin(angle) * movementSpeed);
    } else {
        incrementZ = movementSpeed;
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
        bzero(state->profile, sizeof(*state->profile));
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

static s32 func_0023BE34(u8 *record) {
    u32 slot;
    for (slot = 0; slot < 3; slot++) {
        TerminalMotionState *primary;
        TerminalMotionState *secondary;
        if (!((((MotionActor *)record)->field_A6 >> slot) & 1)) {
            continue;
        }
        primary = ((BattleRosterRecord *)record)->primary_children[slot];
        secondary = ((BattleRosterRecord *)record)->secondary_children[slot];
        if ((primary != 0) & (secondary != 0)) {
            if (class_get_movement_type(((BattleRosterRecord *)record)->primary_class_id.bytes.low,
                           ((BattleRosterRecord *)record)->secondary_class_id.bytes.low) != 1) {
                primary->phaseX += primary->incrementX;
                primary->currentX = primary->startX + primary->phaseX;
                ((EffectPosition *)primary)->scaled[0] = primary->currentX * 30;
                secondary->currentX = primary->currentX;
            } else {
                TerminalProfile *profile;
                s32 step;
                if (((MotionActor *)record)->counter == 1) {
                    primary->profile->index = 0;
                    return 1;
                }
                primary->phaseX += primary->incrementX;
                primary->currentX = primary->startX + primary->phaseX;
                ((EffectPosition *)primary)->scaled[0] = primary->currentX * 30;
                step = primary->profile->index++;
                profile = primary->profile;
                primary->currentY = func_0026CBDC(step, profile->count, profile->first, profile->second, profile->output);
                ((EffectPosition *)primary)->scaled[1] = primary->currentY * 30;
                secondary->currentX = primary->currentX;
            }
        }
    }
    return 0;
}

static u8 func_0023BFE4(u8 *record) {
    u8 equipment[4];
    u8 actionId;
    u16 itemId;
    u8 kind;
    s32 message;
    equipment[0] = ((BattleRosterRecord *)record)->equipment_slot_0;
    equipment[1] = ((BattleRosterRecord *)record)->equipment_slot_1;
    equipment[2] = ((BattleRosterRecord *)record)->equipment_slot_2;
    equipment[3] = ((BattleRosterRecord *)record)->equipment_slot_3;
    itemId = battle_actor_find_weapon(record);
    actionId = class_get_row_attack_id(((BattleRosterRecord *)record)->primary_class_id.bytes.low, (u8)((BattleRosterRecord *)record)->secondary_class_id.word, ((BattleRosterRecord *)record)->secondary_class_id.word == 0x31);
    kind = attack_get_category(actionId);
    if (itemId != 0) {
        ((MotionActor *)record)->field_A4 = equipment_get_element(itemId);
    } else {
        ((MotionActor *)record)->field_A4 = 0;
    }
    if (kind < 2) {
        if (kind == 0) {
            message = 0x5D;
        } else {
            message = 0x5E;
        }
        ((BattleRosterRecord *)record)->action_kind = kind;
        ((BattleRosterRecord *)record)->action_id = actionId;
    } else {
        ((BattleRosterRecord *)record)->action_kind = attack_resolve_effective_category(&actionId, ((BattleRosterRecord *)record)->primary_class_id.bytes.low, ((BattleRosterRecord *)record)->secondary_class_id.bytes.low, actionId, ((BattleRosterRecord *)record)->element, equipment[0], equipment[1], equipment[2], equipment[3]);
        ((BattleRosterRecord *)record)->action_id = actionId;
        message = battle_attack_id_to_effect_id(actionId);
        ((MotionActor *)record)->field_A4 = D_8018AA81[((BattleRosterRecord *)record)->action_id * 16];
    }
    return message;
}

typedef struct {
    BattleChildCallback callback;
    u8 pad_04[0x30];
    s16 level;
    u8 pad_36[0xE];
    Func001F0E64Record pose;
    u8 pad_90[4];
    s32 step;
} MotionChild;

static inline void init_levels(BattleRosterRecord *actor)
{
    unsigned i;
    for (i = 0; i < 3; i++)
        if (actor->primary_children[i])
            ((MotionChild *)actor->primary_children[i])->step = 255 / ((MotionActor *)actor)->duration;
}

static inline void update_levels(BattleRosterRecord *actor, int increasing)
{
    unsigned i;
    for (i = 0; i < 3; i++) {
        MotionChild *child = actor->primary_children[i];
        MotionChild *other = actor->secondary_children[i];
        if (child && child->level != (increasing ? 255 : 0)) {
            if (increasing)
                child->level += child->step;
            else
                child->level -= child->step;
            other->level = child->level / 4;
            if (increasing && child->level > 255) {
                child->level = 255;
                other->level = 63;
            } else if (!increasing && child->level < 0) {
                other->level = 0;
                child->level = 0;
            }
        }
    }
}

static inline void finish_levels(BattleRosterRecord *actor)
{
    unsigned i;
    for (i = 0; i < 3; i++) {
        MotionChild *child = actor->primary_children[i];
        if (child && child->level != 255) {
            child->level = 255;
            ((MotionChild *)actor->secondary_children[i])->level = 63;
        }
    }
}

static inline void set_poses(BattleRosterRecord *actor, unsigned int pose)
{
    unsigned i;
    for (i = 0; i < 3; i++)
        if (actor->primary_children[i])
            func_001F0E64(&((MotionChild *)actor->primary_children[i])->pose, pose);
}

static inline int selected_pose(BattleRosterRecord *actor)
{
    return (u8)battle_art_get_action_pose_selector(actor->primary_class_id.word, actor->secondary_class_id.word,
                             actor->action_id, 0);
}

static inline void update_motion(BattleRosterRecord *actor)
{
    unsigned i;
    if (func_0023BE34((u8 *)actor)) {
        for (i = 0; i < 3; i++) {
            TerminalMotionState *child = actor->primary_children[i];
            if (child && child->profile) {
                resource_free(child->profile);
                ((TerminalMotionState *)actor->primary_children[i])->profile = 0;
            }
        }
    }
}

static inline void move_child(TerminalMotionState *child, BattleRosterRecord *target)
{
    BattleRosterRecord *owner = child->actor;
    float origin[3], destination[3], distance, shortened, dx, dz;
    int x, z;
    u8 sourceRadius = battle_art_get_source_distance_adjustment(owner->primary_class_id.word, owner->secondary_class_id.word);
    u8 targetRadius = battle_art_get_target_distance_adjustment(target->primary_class_id.word, target->secondary_class_id.word);
    int adjustment = (int)sourceRadius + (int)targetRadius;
    origin[0] = child->currentX;
    origin[1] = 0;
    origin[2] = child->currentZ;
    destination[0] = (int)target->world_x;
    destination[1] = 0;
    destination[2] = (int)target->world_z;
    distance = vec3_distance(origin, destination);
    x = child->currentX;
    z = child->currentZ;
    shortened = distance - (float)adjustment;
    dx = shortened * (float)(int)(target->world_x - x) / distance;
    dz = shortened * (float)(int)(target->world_z - z) / distance;
    func_0023B6C4(child, (int)((float)x + dx), (int)((float)z + dz));
}

int func_0023C114(int command, Task23 *task)
{
    ActorPair *pair = (ActorPair *)task->unk10;
    unsigned i;
    switch ((u16)command) {
    case 0x11:
        func_0023B5FC(task);
        break;
    case 0x10:
        bzero(pair, sizeof(*pair));
        /* Keep the retail initialization stores in order with KMC GCC. */
        *(BattleRosterRecord *volatile *)&pair->actor = (BattleRosterRecord *)D_801F0564;
        pair->target = (BattleRosterRecord *)D_801F0568;
        pair->first[0] = 1;
        pair->first[1] = 255;
        pair->second[0] = 2;
        pair->second[1] = 255;
        *(volatile u16 *)&task->state = 0x100;
        break;
    case 0x100:
        ((MotionActor *)pair->actor)->duration = 10;
        ((MotionActor *)pair->target)->duration = 10;
        ((MotionActor *)pair->target)->counter = ((MotionActor *)pair->target)->duration;
        init_levels(pair->actor);
        init_levels(pair->target);
        func_0023B650(task, 0x102);
        break;
    case 0x102:
        update_levels(pair->actor, 1);
        update_levels(pair->target, 1);
        if (--((MotionActor *)pair->actor)->duration <= 0) {
            finish_levels(pair->actor);
            finish_levels(pair->target);
            ((MotionActor *)pair->target)->field_A5 = 1;
            task->state = 0x101;
        }
        break;
    case 0x101:
        if (D_801F0400 == 2) {
            set_poses(pair->target, 0);
            task->state = 0x103;
        }
        break;
    case 0x103: {
        BattleRosterRecord *actor = pair->actor, *target = pair->target;
        int action = func_0023BFE4((u8 *)actor);
        ((MotionActor *)actor)->action = action;
        ((MotionActor *)target)->action = action;
        ((MotionActor *)target)->field_A4 = ((MotionActor *)actor)->field_A4;
        if (actor->action_kind != 0) {
            task->state = 0x105;
            break;
        }
        if (battle_actor_secondary_class_is_10_25_or_123(actor)) {
            task->state = 0x10A;
            break;
        }
        ((MotionActor *)actor)->field_A6 = 255;
        ((MotionActor *)actor)->counter =
            travel_steps(actor, pair->target, (int)actor->world_x, (int)actor->world_z);
        for (i = 0; i < 3; i++) {
            if (actor->primary_children[i]) {
                move_child(actor->primary_children[i], target);
                func_001F0E64(&((MotionChild *)actor->primary_children[i])->pose, 5);
            }
        }
        if (battle_actor_secondary_class_is_71_or_72(actor))
            ((MotionActor *)actor)->counter -= 13;
        ((MotionActor *)actor)->field_A5 = 1;
        task->state = 0x104;
    }
        /* fall through */
    case 0x104:
        update_motion(pair->actor);
        if (--((MotionActor *)pair->actor)->counter <= 0) {
            if (battle_actor_secondary_class_is_71_or_72(pair->actor)) {
                task->hC = 5;
                task->nextState = 0x108;
                task->state = 0;
            } else
                task->state = 0x105;
        }
        break;
    case 0x108: {
        BattleRosterRecord *actor = pair->actor;
        func_0023BA34(actor->primary_children[0], pair->target);
        func_001F0E64(&((MotionChild *)actor->primary_children[0])->pose, 0x28);
        ((MotionActor *)actor)->counter = 8;
        task->state = 0x109;
        break;
    }
    case 0x109:
        update_motion(pair->actor);
        if (--((MotionActor *)pair->actor)->counter <= 0)
            task->state = 0x106;
        break;
    case 0x105: {
        BattleRosterRecord *actor = pair->actor;
        int pose;
        if (actor->action_kind == 4 || actor->action_kind == 5) {
            int *delay = &((MotionActor *)actor)->wait;
            unsigned entry;
            for (entry = 0; entry < 2; entry++)
                if (actor->action_id == D_801EFCD0[entry].action &&
                    actor->secondary_class_id.word == D_801EFCD0[entry].classId)
                    break;
            if (entry < 2) {
                *delay = D_801EFCD0[entry].delay;
                pose = D_801EFCD0[entry].pose;
            } else {
                *delay = 0;
                pose = 0;
            }
        } else {
            pose = selected_pose(actor);
            battle_evaluate_playback_length(&((MotionChild *)actor->primary_children[0])->pose, pose, &((MotionActor *)actor)->wait);
        }
        if (pose)
            set_poses(actor, pose);
        ((MotionActor *)actor)->field_A5 = 1;
        task->hC = ((MotionActor *)actor)->wait;
        task->nextState = 0x106;
        task->state = 0;
        break;
    }
    case 0x106:
        ((MotionActor *)pair->actor)->wait = 0;
        func_0025FC94((s16)((MotionActor *)pair->actor)->action, pair->first, pair->second, 0);
        if (((MotionActor *)pair->actor)->action == 0x5D)
            battle_call_callback_f4(pair->second[0], 1);
        if (((MotionActor *)pair->actor)->action == 0x5E)
            task->state = 0x107;
        else
            task->state = 0x10D;
        break;
    case 0x107:
        ((MotionActor *)pair->actor)->action = 0x5D;
        task->fn(0x106, task);
        break;
    case 0x10A: {
        BattleRosterRecord *actor = pair->actor;
        int pose;
        ((MotionActor *)actor)->field_A6 = 2;
        pose = selected_pose(actor);
        func_001F0E64(&((MotionChild *)actor->primary_children[0])->pose, pose);
        func_001F0E64(&((MotionChild *)actor->primary_children[1])->pose, 7);
        battle_evaluate_playback_length(&((MotionChild *)actor->primary_children[0])->pose, pose, &((MotionActor *)actor)->wait);
        ((MotionActor *)actor)->field_A5 = 1;
        task->hC = ((MotionActor *)actor)->wait;
        task->nextState = 0x10B;
        task->state = 0;
        break;
    }
    case 0x10B: {
        BattleRosterRecord *actor = pair->actor;
        TerminalMotionState *child = actor->primary_children[1];
        ((MotionActor *)actor)->counter =
            travel_steps(actor, pair->target, child->currentX, child->currentZ);
        move_child(actor->primary_children[1], pair->target);
        func_001F0E64(&((MotionChild *)actor->primary_children[1])->pose, 5);
        task->state = 0x10C;
        break;
    }
    case 0x10C:
        func_0023BE34((u8 *)pair->actor);
        if (--((MotionActor *)pair->actor)->counter <= 0) {
            int pose = selected_pose(pair->actor);
            func_001F0E64(&((MotionChild *)pair->actor->primary_children[1])->pose, pose);
            task->state = 0x106;
        }
        break;
    case 0x10D:
        if (((MotionActor *)pair->target)->wait && --((MotionActor *)pair->target)->wait == 0) {
            int id = ((MotionActor *)pair->target)->action;
            int special = 0;
            if (id == 0x20 || id == 0x21 || id == 0x22 || id == 0x23 || id == 0x67)
                special = 1;
            if (!special)
                set_poses(pair->target, 0x12);
            else {
                for (i = 0; i < 3; i++)
                    if (pair->target->primary_children[i])
                        ((MotionChild *)pair->target->primary_children[i])->callback = func_001F7148;
            }
        }
        if (((MotionActor *)pair->actor)->field_D0)
            task->state = 0x10F;
        if (((MotionActor *)pair->target)->wait && ((MotionActor *)pair->target)->wait == ((MotionActor *)pair->target)->field_A7) {
            g_battle_scene_context->result_code = 1;
            ((MotionActor *)pair->actor)->field_A5 = 0;
            ((MotionActor *)pair->target)->field_A5 = 0;
            ((MotionActor *)pair->target)->field_A7 = 0;
            func_0023B650(task, 0x10E);
        }
        break;
    case 0x10E:
        g_battle_scene_context->result_code = 0;
        ((MotionActor *)pair->actor)->field_A5 = 1;
        ((MotionActor *)pair->target)->field_A5 = 1;
        ((MotionActor *)pair->target)->wait = 0;
        task->state = 0x10D;
        break;
    case 0x10F:
        ((MotionActor *)pair->actor)->field_A5 = 0;
        ((MotionActor *)pair->target)->field_A5 = 0;
        func_0023B650(task, 0x110);
        break;
    case 0x110:
        update_levels(pair->actor, 0);
        update_levels(pair->target, 0);
        if (--((MotionActor *)pair->target)->counter <= 0)
            func_0023B650(task, 0x11);
        break;
    case 0x12:
        return task->hE;
    case 0x111:
        task->state = 0x11;
        break;
    }
    return 0;
}

struct Task23 *func_0023D050(u8 *p) {
    D_801F0564 = p;
    D_801F0568 = p + 0xF8;
    return func_0023B588(func_0023C114);
}
