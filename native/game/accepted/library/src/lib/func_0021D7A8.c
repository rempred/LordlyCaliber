#include "game/battle_roster_record.h"

void battle_actor_apply_stat_modifier(BattleRosterRecord *actor, float adjustment);

void func_0021D7A8(void *record)
{
    battle_actor_apply_stat_modifier(record, -0.1f);
}
