#include "game/battle_record_flag.h"
#include "game/battle_roster_record.h"

extern int battle_roster_find_actor_index(void *actor);
extern BattleRosterRecord *battle_select_highest_threat_candidate(BattleRosterRecord *, BattleRosterRecord **, int, unsigned char);

static inline BattleRosterRecord *choose_candidate(BattleRosterRecord *actor,
                                                   BattleRosterRecord **rows,
                                                   int count, unsigned char mode)
{
    BattleRosterRecord **slot;
    int index;

    switch ((unsigned int)func_0020D814(actor)) {
    case 0:
    case 1:
    case 3:
        return battle_select_highest_threat_candidate(actor, rows, count, mode);
    /* KMC places this return before the flag scan in the inlined selector. */
    found:
        return *slot;
    case 2:
        for (index = 0; index < count; index++) {
            slot = &rows[index];
            if (battle_actor_has_flag_9(*slot)) {
                goto found;
            }
        }
        return battle_select_highest_threat_candidate(actor, rows, count, mode);
    }
    return 0;
}

int func_00233FF4(BattleRosterRecord *actor, unsigned char mode)
{
    BattleRosterRecord *rows[6];
    int count = func_002337E4(rows, (!battle_actor_is_side_zero(actor)) << 3, actor->formation_column);

    if (count == 0) {
        return -1;
    }
    return battle_roster_find_actor_index(choose_candidate(actor, rows, count, mode));
}
