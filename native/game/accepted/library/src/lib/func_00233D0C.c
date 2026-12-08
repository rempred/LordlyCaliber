#include "game/battle_record_flag.h"
#include "game/battle_roster_record.h"

extern int rand(void);

static inline BattleRosterRecord *first_flagged_or_random(BattleRosterRecord **rows, int count)
{
    BattleRosterRecord **slot;
    int index;

    for (index = 0; index < count; index++) {
        slot = &rows[index];
        if (battle_actor_has_flag_9(*slot)) {
            goto found;
        }
    }
    if (count <= 0) {
        return 0;
    }
    return rows[rand() % count];
    /* Keep the successful slot return after the random fallback in KMC. */
found:
    return *slot;
}

BattleRosterRecord *func_00233D0C(BattleRosterRecord *source, BattleRosterRecord **rows, int count)
{
    switch ((unsigned int)func_0020D814(source)) {
    case 0:
        return rows[rand() % count];
    case 1: {
        int index;
        int highest_hp = -9999;
        int best_index = -1;

        for (index = 0; index < count; index++) {
            int hp = rows[index]->hp;
            if (highest_hp < hp) {
                highest_hp = hp;
                best_index = index;
            }
        }
        if (best_index >= 0) {
            return rows[best_index];
        }
        return 0;
    }
    case 2:
        return first_flagged_or_random(rows, count);
    case 3: {
        int index;
        int best_score = -9999;
        int best_index = -1;

        for (index = 0; index < count; index++) {
            int score = battle_resolve_single_attack_amount(source, rows[index], 0, 0, 0);
            if (best_score < score) {
                best_score = score;
                best_index = index;
            }
        }
        if (best_index >= 0) {
            return rows[best_index];
        }
        return 0;
    }
    }
    return 0;
}
