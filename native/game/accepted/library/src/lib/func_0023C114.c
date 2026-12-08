#include "game/cold_boot_task.h"
#include "game/battle_callbacks.h"
#include "game/battle_roster_record.h"
#include "game/combat_selector.h"

typedef struct {
    BattleRosterRecord *actor, *target;
    u8 first[2], second[2], unused[4];
} ActorPair;
typedef struct {
    u8 action, classId, pose, delay;
} PoseEntry;
extern PoseEntry D_801EFCD0[];
extern u8 *g_battle_scene_context, *D_801F0564, *D_801F0568;
extern int D_801F0400;

float func_00201670(int, int);
int func_00201798(int, int, int, int);
u8 func_00201838(int, int), func_002018A0(int, int);
void func_0020BDCC(short, int);
int func_0020C120(void *);
int func_0022257C(void *, int, int *);
void func_0023B650(void *, short);
int func_0023BE34(u8 *);
u8 func_0023BFE4(u8 *);
void func_0025FC94(int, u8 *, u8 *, u8 *);
void memset_00023780(void *, int);
void *resource_free(void *);
float vec3_distance(const float *, const float *);

#define FIELD(p, type, off) (*(type *)((u8 *)(p) + (off)))
#define WORD(p, off) FIELD(p, int, off)
#define BYTE(p, off) FIELD(p, u8, off)
#define LEVEL(p) FIELD(p, short, 0x34)
#define STEP(p) WORD(p, 0x94)
#define PROFILE(p) FIELD(p, void *, 0xBC)
#define POSE(p) ((Func001F0E64Record *)((u8 *)(p) + 0x44))
#define COUNTER(p) WORD(p, 0x8C)
#define WAIT(p) WORD(p, 0x88)

static inline void init_levels(BattleRosterRecord *actor)
{
    unsigned i;
    for (i = 0; i < 3; i++)
        if (actor->primary_children[i])
            STEP(actor->primary_children[i]) = 255 / WORD(actor, 0x84);
}
static inline void update_levels(BattleRosterRecord *actor, int increasing)
{
    unsigned i;
    for (i = 0; i < 3; i++) {
        void *child = actor->primary_children[i];
        void *other = actor->secondary_children[i];
        if (child && LEVEL(child) != (increasing ? 255 : 0)) {
            if (increasing)
                LEVEL(child) += STEP(child);
            else
                LEVEL(child) -= STEP(child);
            LEVEL(other) = LEVEL(child) / 4;
            if (increasing && LEVEL(child) > 255) {
                LEVEL(child) = 255;
                LEVEL(other) = 63;
            } else if (!increasing && LEVEL(child) < 0) {
                LEVEL(other) = 0;
                LEVEL(child) = 0;
            }
        }
    }
}
static inline void finish_levels(BattleRosterRecord *actor)
{
    unsigned i;
    for (i = 0; i < 3; i++) {
        void *child = actor->primary_children[i];
        if (child && LEVEL(child) != 255) {
            LEVEL(child) = 255;
            LEVEL(actor->secondary_children[i]) = 63;
        }
    }
}
static inline void set_poses(BattleRosterRecord *actor, unsigned int pose)
{
    unsigned i;
    for (i = 0; i < 3; i++)
        if (actor->primary_children[i])
            func_001F0E64(POSE(actor->primary_children[i]), pose);
}
static inline int selected_pose(BattleRosterRecord *actor)
{
    return (u8)func_00201798(actor->primary_class_id.word, actor->secondary_class_id.word,
                             actor->action_id, 0);
}
static inline void update_motion(BattleRosterRecord *actor)
{
    unsigned i;
    if (func_0023BE34((u8 *)actor)) {
        for (i = 0; i < 3; i++) {
            void *child = actor->primary_children[i];
            if (child && PROFILE(child)) {
                resource_free(PROFILE(child));
                PROFILE(actor->primary_children[i]) = 0;
            }
        }
    }
}

static inline float travel_steps(BattleRosterRecord *owner, BattleRosterRecord *target, int startX,
                                 int startZ)
{
    float origin[3], destination[3];
    int endX = target->world_x, endZ = target->world_z;
    u8 sourceRadius = func_00201838(owner->primary_class_id.word, owner->secondary_class_id.word);
    u8 targetRadius = func_002018A0(target->primary_class_id.word, target->secondary_class_id.word);
    int adjustment = (int)sourceRadius + (int)targetRadius;
    float distance;
    origin[0] = startX;
    origin[1] = 0.0f;
    origin[2] = startZ;
    destination[0] = endX;
    destination[1] = 0.0f;
    destination[2] = endZ;
    distance = vec3_distance(origin, destination);
    distance -= (float)adjustment;
    return distance / func_00201670(owner->primary_class_id.word, owner->secondary_class_id.word);
}
static inline void move_child(void *child, BattleRosterRecord *target)
{
    BattleRosterRecord *owner = FIELD(child, BattleRosterRecord *, 0x40);
    float origin[3], destination[3], distance, shortened, dx, dz;
    int x, z;
    u8 sourceRadius = func_00201838(owner->primary_class_id.word, owner->secondary_class_id.word);
    u8 targetRadius = func_002018A0(target->primary_class_id.word, target->secondary_class_id.word);
    int adjustment = (int)sourceRadius + (int)targetRadius;
    origin[0] = FIELD(child, short, 0x1C);
    origin[1] = 0;
    origin[2] = FIELD(child, short, 0x20);
    destination[0] = (int)target->world_x;
    destination[1] = 0;
    destination[2] = (int)target->world_z;
    distance = vec3_distance(origin, destination);
    x = FIELD(child, short, 0x1C);
    z = FIELD(child, short, 0x20);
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
        memset_00023780(pair, sizeof(*pair));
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
        WORD(pair->actor, 0x84) = 10;
        WORD(pair->target, 0x84) = 10;
        COUNTER(pair->target) = WORD(pair->target, 0x84);
        init_levels(pair->actor);
        init_levels(pair->target);
        func_0023B650(task, 0x102);
        break;
    case 0x102:
        update_levels(pair->actor, 1);
        update_levels(pair->target, 1);
        if (--WORD(pair->actor, 0x84) <= 0) {
            finish_levels(pair->actor);
            finish_levels(pair->target);
            BYTE(pair->target, 0xA5) = 1;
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
        WORD(actor, 0x80) = action;
        WORD(target, 0x80) = action;
        BYTE(target, 0xA4) = BYTE(actor, 0xA4);
        if (actor->action_kind != 0) {
            task->state = 0x105;
            break;
        }
        if (func_0020C120(actor)) {
            task->state = 0x10A;
            break;
        }
        BYTE(actor, 0xA6) = 255;
        COUNTER(actor) =
            travel_steps(actor, pair->target, (int)actor->world_x, (int)actor->world_z);
        for (i = 0; i < 3; i++) {
            if (actor->primary_children[i]) {
                move_child(actor->primary_children[i], target);
                func_001F0E64(POSE(actor->primary_children[i]), 5);
            }
        }
        if (battle_actor_secondary_class_is_71_or_72(actor))
            COUNTER(actor) -= 13;
        BYTE(actor, 0xA5) = 1;
        task->state = 0x104;
    }
        /* fall through */
    case 0x104:
        update_motion(pair->actor);
        if (--COUNTER(pair->actor) <= 0) {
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
        func_001F0E64(POSE(actor->primary_children[0]), 0x28);
        COUNTER(actor) = 8;
        task->state = 0x109;
        break;
    }
    case 0x109:
        update_motion(pair->actor);
        if (--COUNTER(pair->actor) <= 0)
            task->state = 0x106;
        break;
    case 0x105: {
        BattleRosterRecord *actor = pair->actor;
        int pose;
        if (actor->action_kind == 4 || actor->action_kind == 5) {
            int *delay = &WAIT(actor);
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
            func_0022257C(POSE(actor->primary_children[0]), pose, &WAIT(actor));
        }
        if (pose)
            set_poses(actor, pose);
        BYTE(actor, 0xA5) = 1;
        task->hC = WAIT(actor);
        task->nextState = 0x106;
        task->state = 0;
        break;
    }
    case 0x106:
        WAIT(pair->actor) = 0;
        func_0025FC94((s16)WORD(pair->actor, 0x80), pair->first, pair->second, 0);
        if (WORD(pair->actor, 0x80) == 0x5D)
            func_0020BDCC(pair->second[0], 1);
        if (WORD(pair->actor, 0x80) == 0x5E)
            task->state = 0x107;
        else
            task->state = 0x10D;
        break;
    case 0x107:
        WORD(pair->actor, 0x80) = 0x5D;
        task->fn(0x106, task);
        break;
    case 0x10A: {
        BattleRosterRecord *actor = pair->actor;
        int pose;
        BYTE(actor, 0xA6) = 2;
        pose = selected_pose(actor);
        func_001F0E64(POSE(actor->primary_children[0]), pose);
        func_001F0E64(POSE(actor->primary_children[1]), 7);
        func_0022257C(POSE(actor->primary_children[0]), pose, &WAIT(actor));
        BYTE(actor, 0xA5) = 1;
        task->hC = WAIT(actor);
        task->nextState = 0x10B;
        task->state = 0;
        break;
    }
    case 0x10B: {
        BattleRosterRecord *actor = pair->actor;
        void *child = actor->primary_children[1];
        COUNTER(actor) =
            travel_steps(actor, pair->target, FIELD(child, short, 0x1C), FIELD(child, short, 0x20));
        move_child(actor->primary_children[1], pair->target);
        func_001F0E64(POSE(actor->primary_children[1]), 5);
        task->state = 0x10C;
        break;
    }
    case 0x10C:
        func_0023BE34((u8 *)pair->actor);
        if (--COUNTER(pair->actor) <= 0) {
            int pose = selected_pose(pair->actor);
            func_001F0E64(POSE(pair->actor->primary_children[1]), pose);
            task->state = 0x106;
        }
        break;
    case 0x10D:
        if (WAIT(pair->target) && --WAIT(pair->target) == 0) {
            int id = WORD(pair->target, 0x80);
            int special = 0;
            if (id == 0x20 || id == 0x21 || id == 0x22 || id == 0x23 || id == 0x67)
                special = 1;
            if (!special)
                set_poses(pair->target, 0x12);
            else {
                for (i = 0; i < 3; i++)
                    if (pair->target->primary_children[i])
                        FIELD(pair->target->primary_children[i], BattleChildCallback, 0) = func_001F7148;
            }
        }
        if (BYTE(pair->actor, 0xD0))
            task->state = 0x10F;
        if (WAIT(pair->target) && WAIT(pair->target) == BYTE(pair->target, 0xA7)) {
            FIELD(g_battle_scene_context, short, 0x6068) = 1;
            BYTE(pair->actor, 0xA5) = 0;
            BYTE(pair->target, 0xA5) = 0;
            BYTE(pair->target, 0xA7) = 0;
            func_0023B650(task, 0x10E);
        }
        break;
    case 0x10E:
        FIELD(g_battle_scene_context, short, 0x6068) = 0;
        BYTE(pair->actor, 0xA5) = 1;
        BYTE(pair->target, 0xA5) = 1;
        WAIT(pair->target) = 0;
        task->state = 0x10D;
        break;
    case 0x10F:
        BYTE(pair->actor, 0xA5) = 0;
        BYTE(pair->target, 0xA5) = 0;
        func_0023B650(task, 0x110);
        break;
    case 0x110:
        update_levels(pair->actor, 0);
        update_levels(pair->target, 0);
        if (--COUNTER(pair->target) <= 0)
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
