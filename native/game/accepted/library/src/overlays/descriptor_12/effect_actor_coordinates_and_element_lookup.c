/*
 * Expose world coordinates from a BattleRosterRecord
 * or roster index. Resolve the actor's row attack element
 * and map it through D_8021F450 for effect selection.
 */
#include "game/battle_roster_types.h"
#include "game/effect_callbacks_p02.h"
#include "game/effect_math_e04.h"
#include "game/effect_presentation_p06_internal.h"

static const u8 D_8021F450[] = {
    5, 14, 23, 32, 41, 50, 59, 5,
    0, 0, 0, 0, 0, 0, 0, 0,
};
static const u16 s_8021F460[][2] = { { 0, 0 }, { 1, 0 }, { 2, 0 } };
static const u16 *const s_8021F46C[] = {
    s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0],
    s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0],
    s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0],
    s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0],
    s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0],
    s_8021F460[0], s_8021F460[1], s_8021F460[0], s_8021F460[0], s_8021F460[0],
    s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0],
    s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0],
    s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0],
    s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0],
    s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0],
    s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0],
    s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0],
    s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0],
    s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[2],
    s_8021F460[2], s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0],
    s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0],
    s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0],
    s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0],
    s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0],
    s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0],
    s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0],
    s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0],
    s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0],
    s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0],
    s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0],
    s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0], s_8021F460[0],
    s_8021F460[0],
};

extern int battle_actor_resolve_row_attack_element(BattleRosterRecord *value);

void func_0025F6C0(unsigned short *values, int count)
{
    int position;
    int candidate;
    unsigned short swap;

    if (count < 2) {
        return;
    }
    for (position = 0; position < count - 1; position++) {
        for (candidate = position; candidate < count; candidate++) {
            if (values[position] > values[candidate]) {
                swap = values[position];
                values[position] = values[candidate];
                values[candidate] = swap;
            }
        }
    }
}

u32 func_0025F73C(s32 index)
{
    return D_8021F450[index];
}

int func_0025F74C(unsigned int index)
{
    return battle_actor_resolve_row_attack_element(battle_roster_lookup_actor(index));
}

int func_0025F770(void *state)
{
    return (s32)((BattleRosterRecord *)state)->world_x;
}

int battle_roster_get_actor_world_x(unsigned int actor_index)
{
    BattleRosterRecord *actor = battle_roster_lookup_actor(actor_index);

    return (s32)actor->world_x;
}

int func_0025F798(void *state)
{
    return *(s32 *)((BattleRosterRecord *)state)->world_y_bytes;
}

int battle_roster_get_actor_world_y(unsigned int actor_index)
{
    BattleRosterRecord *actor = battle_roster_lookup_actor(actor_index);

    return *(s32 *)actor->world_y_bytes;
}

int func_0025F7C0(void *state)
{
    return (s32)((BattleRosterRecord *)state)->world_z;
}

int battle_roster_get_actor_world_z(unsigned int actor_index)
{
    BattleRosterRecord *actor = battle_roster_lookup_actor(actor_index);

    return (s32)actor->world_z;
}
