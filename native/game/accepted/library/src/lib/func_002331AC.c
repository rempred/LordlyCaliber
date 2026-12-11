#include "game/battle_roster_types.h"
#include "game/battle_record_flag.h"

/* The sort array in battle_schedule_legion_support_attack holds pointers to these roster wrappers. */
typedef struct SideObject {
    BattleRosterRecord roster;
} SideObject;

int func_002331AC(const void *left_slot, const void *right_slot)
{
    SideObject *left = *(SideObject *const *)left_slot;
    SideObject *right = *(SideObject *const *)right_slot;

    if (battle_actor_is_side_zero(left)) {
        return left->roster.formation_row - right->roster.formation_row;
    }
    return right->roster.formation_row - left->roster.formation_row;
}
