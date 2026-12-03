#include "game/battle_dispatch_descriptor.h"
#include "game/battle_roster_record.h"

extern void *battle_roster_lookup_actor(unsigned int index);
extern int func_00235BB0(BattleRosterRecord *, BattleRosterRecord *);
extern int func_00235DC8(BattleRosterRecord *, BattleRosterRecord *);

static inline void collect_powers(BattleRosterRecord *first, BattleRosterRecord *second,
                                  BattleRosterRecord *third, BattleRosterRecord *target,
                                  int *power0, int *power1, int *power2)
{
    int highest, middle, lowest, swap;
    if ((unsigned int)(first->action_kind - 4) < 2) {
        highest = first ? func_00235BB0(first, target) : 0;
        middle = second ? func_00235BB0(second, target) : 0;
        lowest = third ? func_00235BB0(third, target) : 0;
    } else {
        highest = first ? func_00235DC8(first, target) : 0;
        middle = second ? func_00235DC8(second, target) : 0;
        lowest = third ? func_00235DC8(third, target) : 0;
    }
    if (highest < middle) {
        swap = highest;
        highest = middle;
        middle = swap;
        if (middle < lowest) {
            swap = middle;
            middle = lowest;
            lowest = swap;
            if (highest < middle)
                swap = highest;
            highest = middle;
            middle = swap;
        }
    } else if (middle < lowest) {
        swap = middle;
        middle = lowest;
        lowest = swap;
        if (highest < middle)
            swap = highest;
        highest = middle;
        middle = swap;
    }
    *power0 = highest;
    *power1 = middle;
    *power2 = lowest;
}

void func_00239338(DispatchDescriptor *descriptor, BattleRosterRecord *first,
                   BattleRosterRecord *second, BattleRosterRecord *third)
{
    int average, i, flags = 0;

    if (first) {
        average = func_002361EC(first);
        if (second) {
            average += func_002361EC(second);
            if (third) {
                average += func_002361EC(third);
                average /= 3;
            } else {
                average /= 2;
            }
        }
    } else {
        average = 0;
    }
    if (descriptor->header[1] == 2)
        flags |= 1;
    for (i = 0; i < descriptor->count; i++) {
        BattleRosterRecord *target;
        int power[3];
        int amount, modifier;

        if (descriptor->ids[i] >= 20)
            continue;
        target = battle_roster_lookup_actor(descriptor->ids[i]);
        collect_powers(first, second, third, target, &power[0], &power[1], &power[2]);
#define COMBINED_AMOUNT(base) func_0023697C(first, target, (float)(base), 0, 0, flags)
        amount = 0;
        switch (descriptor->bytes[i]) {
        case 0: amount = COMBINED_AMOUNT(power[0]); break;
        case 1: amount = COMBINED_AMOUNT(power[0] / 2); break;
        case 2: amount = COMBINED_AMOUNT(power[0] + power[1] / 2); break;
        case 3: amount = COMBINED_AMOUNT((power[0] + power[1] + power[2]) / 2); break;
        case 4: amount = COMBINED_AMOUNT(power[0] + power[1]); break;
        case 5: amount = COMBINED_AMOUNT(power[0] + power[1] + power[2] / 2); break;
        case 6: amount = COMBINED_AMOUNT(power[0] + power[1] + power[2]); break;
        case 7: amount = COMBINED_AMOUNT((power[0] + power[1]) / 2); break;
        case 8: amount = COMBINED_AMOUNT((power[0] + power[1]) / 4); break;
        case 9: amount = COMBINED_AMOUNT(power[0]) / 2; break;
        }
#undef COMBINED_AMOUNT
        modifier = 0;
        switch (descriptor->halfwords[i]) {
        case 0: modifier = average; break;
        case 1: modifier = 0; break;
        case 2: modifier = 100; break;
        }
        descriptor->values[i] = amount;
        descriptor->halfwords[i] = modifier;
    }
}
