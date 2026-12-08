#include "common/types.h"
#include "game/battle_dispatch_descriptor.h"
#include "game/battle_roster_record.h"

extern void *battle_roster_lookup_actor(u32 actor_index);
extern int battle_compute_dexterity_attack_power(BattleRosterRecord *actor, BattleRosterRecord *target);
extern int battle_compute_magic_attack_power(BattleRosterRecord *actor, BattleRosterRecord *target);

static inline void collect_attack_powers(BattleRosterRecord *first, BattleRosterRecord *second,
                                         BattleRosterRecord *third, BattleRosterRecord *target,
                                         int *power0, int *power1, int *power2)
{
    int highest;
    int middle;
    int lowest;
    int swap;

    if ((u32)(first->action_kind - 4) < 2) {
        highest = first != (void *)0 ? battle_compute_dexterity_attack_power(first, target) : 0;
        middle = second != (void *)0 ? battle_compute_dexterity_attack_power(second, target) : 0;
        lowest = third != (void *)0 ? battle_compute_dexterity_attack_power(third, target) : 0;
    } else {
        highest = first != (void *)0 ? battle_compute_magic_attack_power(first, target) : 0;
        middle = second != (void *)0 ? battle_compute_magic_attack_power(second, target) : 0;
        lowest = third != (void *)0 ? battle_compute_magic_attack_power(third, target) : 0;
    }

    if (highest < middle) {
        swap = highest;
        highest = middle;
        middle = swap;
        if (middle < lowest) {
            swap = middle;
            middle = lowest;
            lowest = swap;
            /* Retail binary omits braces here, executing the final swap unconditionally. */
            if (highest < middle) {
                swap = highest;
            }
            highest = middle;
            middle = swap;
        }
    } else if (middle < lowest) {
        swap = middle;
        middle = lowest;
        lowest = swap;
        /* Retail binary omits braces here, executing the final swap unconditionally. */
        if (highest < middle) {
            swap = highest;
        }
        highest = middle;
        middle = swap;
    }

    *power0 = highest;
    *power1 = middle;
    *power2 = lowest;
}

static inline int compute_combined_attack_amount(BattleRosterRecord *actor, BattleRosterRecord *target,
                                                 int base_power, int flags)
{
    return battle_compute_attack_amount(actor, target, (float)base_power, 0, 0, flags);
}

void battle_evaluate_combined_attack_amounts(BattleDispatchDescriptor *descriptor, BattleRosterRecord *first,
                                             BattleRosterRecord *second, BattleRosterRecord *third)
{
    int average;
    int target_index;
    int flags = 0;

    if (first != (void *)0) {
        average = func_002361EC(first);
        if (second != (void *)0) {
            average += func_002361EC(second);
            if (third != (void *)0) {
                average += func_002361EC(third);
                average /= 3;
            } else {
                average /= 2;
            }
        }
    } else {
        average = 0;
    }

    if (descriptor->header[1] == 2) {
        flags |= 1;
    }

    for (target_index = 0; target_index < descriptor->count; target_index++) {
        BattleRosterRecord *target;
        int power[3];
        int amount;
        int modifier;

        if (descriptor->ids[target_index] >= 20) {
            continue;
        }
        target = battle_roster_lookup_actor(descriptor->ids[target_index]);
        collect_attack_powers(first, second, third, target, &power[0], &power[1], &power[2]);

        amount = 0;
        switch (descriptor->bytes[target_index]) {
        case 0:
            amount = compute_combined_attack_amount(first, target, power[0], flags);
            break;
        case 1:
            amount = compute_combined_attack_amount(first, target, power[0] / 2, flags);
            break;
        case 2:
            amount = compute_combined_attack_amount(first, target, power[0] + power[1] / 2, flags);
            break;
        case 3:
            amount = compute_combined_attack_amount(first, target, (power[0] + power[1] + power[2]) / 2, flags);
            break;
        case 4:
            amount = compute_combined_attack_amount(first, target, power[0] + power[1], flags);
            break;
        case 5:
            amount = compute_combined_attack_amount(first, target, power[0] + power[1] + power[2] / 2, flags);
            break;
        case 6:
            amount = compute_combined_attack_amount(first, target, power[0] + power[1] + power[2], flags);
            break;
        case 7:
            amount = compute_combined_attack_amount(first, target, (power[0] + power[1]) / 2, flags);
            break;
        case 8:
            amount = compute_combined_attack_amount(first, target, (power[0] + power[1]) / 4, flags);
            break;
        case 9:
            amount = compute_combined_attack_amount(first, target, power[0], flags) / 2;
            break;
        }

        modifier = 0;
        switch (descriptor->halfwords[target_index]) {
        case 0:
            modifier = average;
            break;
        case 1:
            modifier = 0;
            break;
        case 2:
            modifier = 100;
            break;
        }

        descriptor->values[target_index] = amount;
        descriptor->halfwords[target_index] = modifier;
    }
}
