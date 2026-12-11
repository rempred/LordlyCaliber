#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"
#include "game/battle_scene.h"

static inline int battle_actor_is_side_zero_inline(void *record) {
    BattleRosterRecord *u = record;

    if (u == ((void *)0)) {
        return 0;
    }
    return ((u->battle_flags >> 8) ^ 1) & 1;
}
static inline s32 battle_actor_has_flag_12_inline(void *record) {
    BattleRosterRecord *u = record;
    if (u == ((void *)0)) {
        return 0;
    }
    return (u->battle_flags >> 12) & 1;
}
static inline int battle_actor_is_absent_or_has_flag_0_inline(void *record) {
    if (record == 0) {
        return 1;
    }
    return ((const BattleRosterRecord *)record)->battle_flags & 1;
}
static inline int battle_actor_has_flag_1_inline(void *record) {
    if (record == 0) {
        return 0;
    }
    return (((const BattleRosterRecord *)record)->battle_flags >> 1) & 1;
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
s32 func_0020F80C(void) {
    s32 enemy = 0;
    s32 player = 0;
    s32 actor_index;
    BattleRosterRecord *u;
    for (actor_index = 0; actor_index < 20; actor_index++) {
        u = battle_roster_lookup_actor_inline(actor_index);
        if (battle_actor_is_absent_or_has_flag_0_inline(u)) {
            continue;
        }
        if (battle_actor_has_flag_12_inline(u)) {
            continue;
        }
        if (battle_actor_has_flag_1_inline(u)) {
            continue;
        }
        if (battle_actor_is_side_zero_inline(u)) {
            player++;
        } else {
            enemy++;
        }
    }
    return (player == 0) | (enemy == 0);
}
