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

int func_0020BF6C(void);

int battle_actor_can_trigger_persuasion(void *record)
{
    BattleRosterRecord *actor = record;
    u8 threshold;

    if (!func_0020BF6C() || battle_actor_is_absent_or_has_flag_0(actor) ||
        battle_actor_is_side_zero(actor) || battle_actor_has_flag_1(actor) ||
        battle_actor_has_flag_3(actor) || battle_actor_has_flag_2(actor)) {
        return 0;
    }
    lookup_class_values(actor->primary_class_id.bytes.low, 0, &threshold, 0);
    return actor->hp * 100 / actor->max_hp <= threshold;
}
