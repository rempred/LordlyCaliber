/*
 * Look up formation rows and columns for effect targets. Build two
 * Lightning paths with func_00279D58, offsetting alternate points along Z.
 */
#include "game/battle_roster_types.h"
#include "game/effect_presentation_p06_internal.h"

typedef float f32;

typedef struct P06Vec79A90 { float x, y, z; } P06Vec79A90;

typedef struct P06Point79A90 { s16 x, y, z; } P06Point79A90;

typedef struct P06State79A90 {
    u16 value_00;
    u16 unknown_02;
    u16 value_04;
    P06Point79A90 value_06[12];
} P06State79A90;

typedef struct P06Offsets79A90 { u16 values[4]; } P06Offsets79A90;

extern const P06Offsets79A90 p06_offsets_80225880;

int func_0024BD8C(int value);
struct SupplementBoundsRecord;
int battle_actor_get_pose_y_offset(struct SupplementBoundsRecord *record);
u32 func_00022e60(void);

static int func_00279A58(void *state);

s32 func_00279920(u8 value)
{
    s16 kind = func_0024BCA0(value);
    if (kind == 0xFF)
        return -1;
    switch (kind) {
    case 0:
        return func_00279A50(battle_roster_lookup_actor(value));
    case 1:
        return func_0024BD60(value);
    case 2:
        return func_0024BD60(value);
    default:
        return -1;
    }
}

s32 func_002799B8(u8 value)
{
    s16 kind = func_0024BCA0(value);
    if (kind == 0xFF) {
        return -1;
    }
    switch (kind) {
        case 0:
            return func_00279A58(battle_roster_lookup_actor(value));
        case 1:
            return func_0024BD8C(value);
        case 2:
            return func_0024BD8C(value);
        default:
            return -1;
    }
}

int func_00279A50(void *state)
{
    return ((BattleRosterRecord *)state)->formation_row;
}

static int func_00279A58(void *state)
{
    return ((BattleRosterRecord *)state)->formation_column;
}

f32 func_00279A60(u8 value)
{
    return battle_actor_get_pose_y_offset(battle_roster_lookup_actor(value));
}

u8 func_00279A90(P06Vec79A90 *first, P06Vec79A90 *second, P06State79A90 *state)
{
    P06Vec3 step;
    P06Offsets79A90 offsets = p06_offsets_80225880;
    s16 parity = state->value_00;
    s16 spacing = state->value_04;
    s16 count, i;
    P06Point79A90 *points = state->value_06;

    func_0024C7A4(&step, second, first);
    count = func_0025EF78(&step) / spacing;
    if (count >= 12)
        count = 11;
    step.x /= count;
    step.y /= count;
    step.z /= count;
    points[0].x = first->x;
    points[0].y = first->y;
    points[0].z = first->z;
    /* Keep the observed nonzero short-counter guard as well as the bound. */
    for (i = 1; i != 0; i++) {
        P06Point79A90 *point;
        if (i >= count)
            break;
        /* Keep the byte displacement before the base in the address producer. */
        point = (P06Point79A90 *)((u32)(i * sizeof(*point)) + (u32)points);
        point->x = first->x + step.x * i;
        point->y = first->y + step.y * i;
        point->z = first->z + step.z * i;
        if ((s16)(i % 2) == parity)
            point->z += offsets.values[(s32)func_00022e60() % 2];
    }
    points[count].x = second->x;
    points[count].y = second->y;
    points[count].z = second->z;
    if (count <= 0)
        count = 1;
    return count;
}

u8 func_00279D58(struct P06Vec79A90 *first, struct P06Vec79A90 *second, u8 *state)
{
    func_00279A90(first, second, (P06State79A90 *)state);
    return func_00279A90(first, second, (P06State79A90 *)(state + 0x50));
}
