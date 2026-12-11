extern const double D_801E6658;
#include "common/types.h"
#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"

void *resource_dma_read(void *buffer, u32 key);
void *resource_free(void *pointer);

static inline void lookup_class_values(u8 class_id, u8 *first, u8 *second, u8 *third)
{
    u8 *resource = resource_dma_read(0, 0x31D32C);
    u8 *table = resource + ((s32 *)resource)[1];
    int offset;

    for (offset = 0; table[offset] != 0xFF; offset += 4) {
        if (table[offset] == class_id) {
            break;
        }
    }
    if (first) {
        *first = table[offset + 1];
    }
    if (second) {
        *second = table[offset + 2];
    }
    if (third) {
        *third = table[offset + 3];
    }
    resource_free(resource);
}

extern u8 D_801936E0;

void *battle_roster_lookup_actor(u32 index);
int func_00214750(int first_class, int second_class);
int rand(void);

int battle_roll_persuasion_outcome(void)
{
    BattleRosterRecord *leader;
    int index;
    u8 hp_target, chance;

    if (D_801936E0) {
        return 0;
    }
    leader = battle_roster_find_first_side_zero_with_flag_9();
    for (index = 0; index < 20; index++) {
        BattleRosterRecord *actor = battle_roster_lookup_actor(index);
        float class_chance, adjustment;
        float roll;

        if (battle_actor_is_absent_or_has_flag_0(actor) || battle_actor_has_flag_1(actor) ||
            battle_actor_has_flag_3(actor) || battle_actor_has_flag_2(actor) ||
            !battle_actor_is_side_one(actor)) {
            continue;
        }
        class_chance = func_00214750(leader ? leader->secondary_class_id.word : 0,
                                     actor->secondary_class_id.word);
        lookup_class_values(actor->primary_class_id.bytes.low, &hp_target, 0, &chance);
        adjustment = __builtin_fabs((double)(hp_target - (float)actor->hp / actor->max_hp)) * D_801E6658;

        roll = rand() % 100;
        class_chance += adjustment;
        if (roll < class_chance) {
            return 0;
        }
        roll = rand() % 100;
        if (roll < (float)chance) {
            return 2;
        }
        return 1;
    }
    return 3;
}
