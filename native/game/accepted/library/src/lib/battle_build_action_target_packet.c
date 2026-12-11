#include "common/types.h"
#include "game/battle_dispatch_descriptor.h"
#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"
#include "game/equipment_data.h"

typedef struct BattleActionEntry {
    u8 prefix[2];
    u8 header[8];
    u8 tail[6];
} BattleActionEntry;

extern BattleActionEntry g_battle_action_table[];
extern void func_00023780(void *destination, unsigned int size);
extern int D_801BDFBC(u8 action);
extern int D_801BE0C0(int action_value);
extern void *battle_roster_lookup_actor(unsigned int actor_index);
extern int battle_actor_has_clear_front_lane(BattleRosterRecord *actor);
extern int D_801C8F24(void *actor);
extern int D_801C8ED4(int action_value);
extern int battle_roster_find_actor_index(void *actor);
extern int D_801C8BC0(u8 actor_index, u8 target_index);
extern int D_801CA038(void *actor, int cap);
extern int rand(void);
extern int D_801CA384(void *actor);
extern BattleRosterRecord *battle_select_highest_threat_candidate(BattleRosterRecord *actor, BattleRosterRecord **candidates, int count, u8 mode);
extern int battle_choose_best_pattern_target(int target_index, int pattern, int side_flag, int action_value);

#define ACTOR_TARGET_INDEX(actor) (*(int *)(actor)->target_actor_index_bytes)

static inline BattleRosterRecord *choose_priority_target(BattleRosterRecord *actor,
                                                         BattleRosterRecord **candidates,
                                                         int count, u8 mode)
{
    int i;
    BattleRosterRecord **cursor;

    switch ((unsigned int)D_801CA384(actor)) {
    case 0:
    case 1:
    case 3:
        return battle_select_highest_threat_candidate(actor, candidates, count, mode);
    found_priority:
        return *cursor;
    case 2:
        for (i = 0; i < count; i++) {
            cursor = &candidates[i];
            if (battle_actor_has_flag_9(*cursor)) {
                goto found_priority;
            }
        }
        return battle_select_highest_threat_candidate(actor, candidates, count, mode);
    }
    return 0;
}

static inline void select_standard_target(BattleRosterRecord *actor, BattleDispatchDescriptor *packet)
{
    BattleRosterRecord *candidates[6];
    u8 mode = packet->header[1];
    BattleRosterRecord *chosen;

    if (mode == 8 || mode == 10 || mode == 4) {
        u8 selected_mode = packet->header[1];
        int count = func_002337E4(candidates, (!battle_actor_is_side_zero(actor)) << 3, actor->formation_column);
        if (count != 0) {
            chosen = choose_priority_target(actor, candidates, count, selected_mode);
            goto assign_target;
        } else {
            ACTOR_TARGET_INDEX(actor) = -1;
        }
    } else {
        int count = func_002337E4(candidates, (!battle_actor_is_side_zero(actor)) << 3, actor->formation_column);
        if (count != 0) {
            chosen = func_00233D0C(actor, candidates, count);
        assign_target:
            ACTOR_TARGET_INDEX(actor) = battle_roster_find_actor_index(chosen);
        } else {
            ACTOR_TARGET_INDEX(actor) = -1;
        }
    }
}

void battle_build_action_target_packet(BattleDispatchDescriptor *packet, u8 action, BattleRosterRecord *actor)
{
    u8 action_value;
    u8 pattern;

    func_00023780(packet, sizeof(*packet));
    packet->header[0] = g_battle_action_table[action].header[0];
    packet->header[1] = g_battle_action_table[action].header[1];
    packet->header[2] = g_battle_action_table[action].header[2];
    packet->header[3] = g_battle_action_table[action].header[3];
    packet->header[4] = g_battle_action_table[action].header[4];
    packet->header[5] = g_battle_action_table[action].header[5];
    packet->header[6] = g_battle_action_table[action].header[6];
    packet->header[7] = g_battle_action_table[action].header[7];
    ACTOR_TARGET_INDEX(actor) = -1;
    if (packet->header[0] == 0) {
        return;
    }

    action_value = D_801BDFBC(action);
    if ((u8)attack_get_category(action) == 3) {
        pattern = D_801BE0C0(action_value);
    } else {
        switch (packet->header[0]) {
        case 2:
            pattern = 6;
            break;
        case 3:
            pattern = 2;
            break;
        case 4:
            pattern = 12;
            break;
        case 5:
            pattern = 10;
            break;
        case 6:
            pattern = 5;
            break;
        case 1:
        case 7:
        case 8:
        case 9:
        case 10:
        default:
            pattern = 1;
            break;
        }
    }
    packet->header[8] = pattern;

    if (pattern == 14) {
        int i;

        for (i = 0; i < 20; i++) {
            BattleRosterRecord *candidate = battle_roster_lookup_actor(i);
            if (!battle_actor_is_absent_or_has_flag_0(candidate) &&
                battle_actor_is_side_zero(actor) == battle_actor_is_side_zero(candidate)) {
                ACTOR_TARGET_INDEX(actor) = i;
                packet->count = 1;
                packet->ids[0] = i;
                ((u8 *)packet->values)[0] = 0;
                return;
            }
        }
        return;
    }

    if (pattern == 12) {
        int i;

        for (i = 0; i < 20; i++) {
            BattleRosterRecord *candidate = battle_roster_lookup_actor(i);
            if (battle_actor_is_absent_or_has_flag_0(candidate) ||
                battle_actor_is_side_zero(actor) == battle_actor_is_side_zero(candidate)) {
                continue;
            }
            if (actor->formation_column == candidate->formation_column && !battle_actor_has_clear_front_lane(candidate)) {
                continue;
            }
            packet->ids[packet->count] = i;
            if (D_801C8F24(candidate)) {
                packet->halfwords[packet->count] = 1;
            } else {
                packet->halfwords[packet->count] = 2;
            }
            packet->count++;
        }
        return;
    }

    if (D_801C8ED4(action_value)) {
        int actor_index = battle_roster_find_actor_index(actor);
        int best_score = -1;
        int best_index = -1;
        int i;

        for (i = 0; i < 20; i++) {
            BattleRosterRecord *candidate = battle_roster_lookup_actor(i);
            int score;

            if (!candidate || battle_actor_is_absent_or_has_flag_0(candidate) ||
                battle_actor_has_flag_12(candidate) || D_801C8BC0(actor_index, i) ||
                battle_actor_secondary_class_is_45_to_48(candidate)) {
                continue;
            }
            score = D_801CA038(candidate, 999);
            score = score * 100 / (candidate->hp + score);
            if (best_score == score) {
                best_score -= rand() & 1;
            }
            if (best_score < score) {
                best_score = score;
                best_index = i;
            }
        }
        ACTOR_TARGET_INDEX(actor) = best_index;
        ACTOR_TARGET_INDEX(actor) = battle_choose_best_pattern_target(
            ACTOR_TARGET_INDEX(actor), pattern, !battle_actor_is_side_zero(actor), action_value);
    } else if ((u8)(pattern - 5) < 2) {
        ACTOR_TARGET_INDEX(actor) = battle_actor_is_side_zero(actor) ? 24 : 42;
    } else {
        select_standard_target(actor, packet);
        ACTOR_TARGET_INDEX(actor) = battle_choose_best_pattern_target(
            ACTOR_TARGET_INDEX(actor), pattern, battle_actor_is_side_zero(actor), action_value);
    }

    battle_expand_target_pattern(packet, pattern, ACTOR_TARGET_INDEX(actor));
}
