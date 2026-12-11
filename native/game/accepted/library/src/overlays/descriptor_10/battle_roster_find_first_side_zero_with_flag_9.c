#include "game/battle_record_flag.h"
#include "game/battle_roster_record.h"
#include "game/battle_scene.h"

static inline int battle_actor_is_side_zero_inline(void *record) {
    BattleRosterRecord *actor = record;

    if (actor == ((void *)0)) {
        return 0;
    }
    return ((actor->battle_flags >> 8) ^ 1) & 1;
}
static inline int battle_actor_has_flag_9_inline(void *record) {
    if (record == 0) {
        return 0;
    }
    return (((const BattleRosterRecord *)record)->battle_flags >> 9) & 1;
}
static inline BattleRosterRecord *battle_roster_lookup_actor_inline(u32 actor_index) {
    u8 *scene_bytes = (u8 *)g_battle_scene_context;
    s32 roster_byte_offset;
    if (actor_index < 20) {
        roster_byte_offset = actor_index * 0xF8;
        if (((BattleRosterRecord *)(scene_bytes + roster_byte_offset + 0x1C4))->primary_class_id.word != 0) {
            return (BattleRosterRecord *)(scene_bytes + (roster_byte_offset + 0x1C4));
        }
    }
    return ((void *)0);
}
BattleRosterRecord *battle_roster_find_first_side_zero_with_flag_9(void) {
    s32 actor_index;
    BattleRosterRecord *actor;
    for (actor_index = 0; actor_index < 20; actor_index++) {
        actor = battle_roster_lookup_actor_inline(actor_index);
        if (battle_actor_is_side_zero_inline(actor) && battle_actor_has_flag_9_inline(actor)) {
            return actor;
        }
    }
    return ((void *)0);
}
