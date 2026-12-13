#include "game/battle_roster_types.h"

/* The class allocation moves with the project. Its linked entry follows this
 * function in the original height owner's allocation. */
extern int (*const lc_height_entry)(const BattleRosterRecord *);
int battle_actor_get_pose_y_offset(const BattleRosterRecord *actor)
{
    return lc_height_entry(actor);
}
