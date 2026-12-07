#include "game/battle_roster_record.h"

static __inline__ int is_secondary_class_one(BattleRosterRecord *actor)
{
    if (!actor) return 0;
    return actor->secondary_class_id.word == 1;
}

static __inline__ int active_groups(int hp, int max_hp)
{
    int third = max_hp / 3;
    int groups = 0;
    int capped;

    while (hp > 0) {
        hp -= third;
        groups++;
    }
    capped = 3;
    if (groups < 4) capped = groups;
    groups = capped;
    return groups;
}

static __inline__ int group_capacity(int max_hp, int groups)
{
    int third = max_hp / 3;
    if (groups == 3) return max_hp;
    return third * groups;
}

int func_0020D4C8(void *record, int amount)
{
    BattleRosterRecord *actor = record;
    int cap;

    if (is_secondary_class_one(actor)) {
        int max_hp = actor->max_hp;
        int groups = active_groups(actor->hp, max_hp);
        cap = group_capacity(max_hp, groups);
    } else {
        cap = actor->max_hp;
    }
    if (cap < actor->hp + amount) amount = cap - actor->hp;
    return amount;
}
