#include "common/types.h"
#include "game/battle_roster_record.h"

extern int battle_compute_physical_attack_power(BattleRosterRecord *actor, BattleRosterRecord *target);
extern int battle_compute_dexterity_attack_power(BattleRosterRecord *actor, BattleRosterRecord *target);
extern int battle_compute_magic_attack_power(BattleRosterRecord *actor, BattleRosterRecord *target);

int battle_resolve_single_attack_amount(BattleRosterRecord *actor, BattleRosterRecord *target,
                                        int secondary, int fixed_amount, int flags)
{
    float power;

    if ((u8)(actor->action_kind - 4) < 2) {
        power = battle_compute_dexterity_attack_power(actor, target);
    } else if (actor->action_kind == 3) {
        power = battle_compute_magic_attack_power(actor, target);
    } else {
        power = battle_compute_physical_attack_power(actor, target);
    }
    return battle_compute_attack_amount(actor, target, power, secondary, fixed_amount, flags);
}
