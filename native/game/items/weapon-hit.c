/* Adapted from accepted battle/func_0022A964.c (physical nonlethal hit).
 * The caller supplies a valid battle actor. Combine pure status predicates and
 * share timing/pose paths to fit six effects in the original 0x498-byte owner.
 * Weapon B23: 02 Sleep, 04 Paralysis, 08 Petrification, 20 Poison,
 * 40 Power Up, 80 Power Down. Existing ailments keep priority for combinations.
 * The retail secondary dispatcher owns eligibility and attribute updates.
 * Events 27/29/2A replay Poison/Power Up/Power Down on the struck actor.
 */
#include "game/battle_scene.h"
#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"
#include "game/battle_child_sprite.h"

static inline ChildPose *primary_pose(BattleRosterRecord *actor) {
    ChildView *child = actor->primary_children[0];
    return &child->record;
}

static inline int is_petrified(const BattleRosterRecord *actor) {
    return (actor->battle_flags & 2) != 0;
}

static inline int is_asleep(const BattleRosterRecord *actor) {
    return (actor->battle_flags & 4) != 0;
}

static inline int is_paralyzed(const BattleRosterRecord *actor) {
    return (actor->battle_flags & 8) != 0;
}

static inline int is_poisoned(const BattleRosterRecord *actor) {
    return (actor->battle_flags & 16) != 0;
}

void func_0022B06C(void *, u8 *);
BattleRosterRecord *battle_roster_lookup_actor(unsigned int index);
void battle_command_insert_actor_only(s32, s32, void *);
void battle_command_insert_1_payload_word(s32, s32, void *, s32);
void battle_command_insert_2_payload_words(s32, s32, void *, s32, s32);
void battle_command_insert_3_payload_words(s32, s32, void *, s32, s32, s32);
s32 battle_write_back_and_query_result_flags(void);
s32 battle_evaluate_playback_length(void *, s32, s32 *);
s32 battle_actor_matches_result_selector(void *, u16);
s32 func_0002CBCC(void);

void func_0022A964(BattleRosterRecord *record, s32 initial_time, s32 mode, s32 parameter,
                   u8 flags) {
    s32 event_code;
    u32 sample0;
    u32 sample1;
    s32 next_time;
    s32 scan_result;
    s32 index;
    s32 time;
    s32 mode_bits;
    s32 scan_mask;
    u32 luck;
    BattleRosterRecord *entry;
    time = initial_time;
    if (is_petrified(record) == 0) {
        event_code = 0x12;
        if (mode != 0) {
            event_code = 0xD;
        }
        battle_command_insert_1_payload_word(event_code, time, record, 0xFF);
        time += battle_evaluate_playback_length(primary_pose(record),
                                                ((0 - (mode == 0)) & 0x1A) | 0x12, 0);
    } else {
        battle_command_insert_actor_only(0x2C, time, record);
    }
    if (mode != 0 && (record->battle_flags & 0xE) == 4) {
        luck = record->luck;
        sample0 = func_0002CBCC();
        sample1 = func_0002CBCC();
        if (luck >=
            (u32)((((sample0 << 0x12) & 0x0C000000) | (sample1 << 0xF) | func_0002CBCC()) % 100)) {
            battle_command_insert_1_payload_word(0x26, time, record, 0xFF);
            record->battle_flags = (record->battle_flags & ~4);
            time += battle_evaluate_playback_length(primary_pose(record), 0x23, 0);
            if (is_poisoned(record) != 0) {
                battle_command_insert_1_payload_word(0x27, time, record, 0xFF);
            }
        }
    }
    mode_bits = flags & 0xE;
    if (mode_bits != 0) {
        if (flags & 8) {
            if (is_petrified(record) == 0) {
                battle_command_insert_1_payload_word(0x23, time, record, 0xFF);
                time += battle_evaluate_playback_length(primary_pose(record), 0x26, 0);
                time += 0x16;
                battle_command_insert_actor_only(0x2C, time, record);
                record->battle_flags = ((record->battle_flags & ~0x1C) | 2);
                if (record->scheduled_time < time) {
                    record->scheduled_time = time;
                }
                scan_mask = battle_write_back_and_query_result_flags();
                g_battle_scene_context->result_flags = scan_mask;
                if (scan_mask & 0xFFFF) {
                    index = 0;
                    do {
                        entry = battle_roster_lookup_actor(index);
                        scan_result = battle_actor_is_absent_or_has_flag_0(entry);
                        index += 1;
                        if (scan_result == 0) {
                            entry->actions_used = entry->action_limit;
                        }
                    } while (index < 0x14);
                    if (battle_actor_matches_result_selector(
                            record, g_battle_scene_context->result_flags) != 0) {
                        battle_command_insert_2_payload_words(0x1D, time, record, 0xFF, 0x24);
                        next_time =
                            time + battle_evaluate_playback_length(primary_pose(record), 0x24, 0);
                        if (record->scheduled_time < next_time) {
                            record->scheduled_time = next_time;
                        }
                    }
                }
            } else {
                goto default_path;
            }
        } else if (flags & 4) {
            if (((record->battle_flags & 0xA) == 0)) {
                battle_command_insert_3_payload_words(0x1A, time, record, 0xFF, time + 0x64,
                                                      parameter & 0xFF);
                time = time + battle_evaluate_playback_length(primary_pose(record), 0x20, 0);
                record->battle_flags = ((record->battle_flags & ~0x14) | 8);
                goto finish;
            } else {
                goto default_path;
            }
        } else if ((flags & 2) && ((record->battle_flags & 0xE) == 0)) {
            battle_command_insert_1_payload_word(0x25, time, record, 0xFF);
            time = time + battle_evaluate_playback_length(primary_pose(record), 0x22, 0);
            record->battle_flags = ((record->battle_flags & ~0x10) | 4);
            goto finish;
        } else {
            goto default_path;
        }
    } else {
        u8 effect = (flags & 0x20) ? 10 : (flags & 0x40) ? 5 : (flags & 0x80) ? 6 : 0;
        if (effect) {
            func_0022B06C(record, &effect);
            if (effect)
                battle_command_insert_1_payload_word(effect == 10 ? 0x27 : effect + 0x24, time,
                                                     record, 0xFF);
        }
    default_path:
        if (is_petrified(record) == 0) {
            s32 pose = is_paralyzed(record) ? 0x20 : is_asleep(record) ? 0x22 : 0;
            if (pose) {
                battle_command_insert_2_payload_words(0x1D, time, record, 0xFF, pose);
                time += battle_evaluate_playback_length(primary_pose(record), pose, 0);
            }
        }
    finish:
        if (record->scheduled_time < time) {
            record->scheduled_time = time;
        }
    }
}
