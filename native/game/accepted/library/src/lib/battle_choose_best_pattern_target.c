#include "game/battle_roster_types.h"
#include "game/battle_position_lookup.h"
#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"

extern void *battle_roster_lookup_actor(unsigned int);
extern const unsigned char *D_801F6B80[];
extern const unsigned char *D_801F6BCC[];

static inline void formation_position(int target, int *column, int *row)
{
    if (target < 20) {
        BattleRosterRecord *actor = battle_roster_lookup_actor(target);
        int actor_column = actor->formation_column;
        int actor_row = actor->formation_row;
        *column = actor_column;
        *row = actor_row;
    } else if (target < 47) {
        target -= 20;
        *column = target % 3;
        *row = target / 3;
    } else if (target < 87) {
        target -= 47;
        *column = target % 4;
        *row = target / 4;
    } else {
        *column = -1;
        *row = -1;
    }
}

static inline int formation_target(BattleRosterRecord *actor)
{
    int row_offset = actor->formation_row * 3;
    int column_base = actor->formation_column + 20;
    return row_offset + column_base;
}

#define ELIGIBLE_ACTOR(a) ((a) && !battle_actor_is_absent_or_has_flag_0(a) && !battle_actor_has_flag_12(a))

int battle_choose_best_pattern_target(int target, int pattern_value, int side, int action_value)
{
    unsigned char pattern = pattern_value;
    unsigned char action = action_value;
    BattleRosterRecord *actor;
    const unsigned char *candidates;
    int position, column, row;
    int cross_weight, square_weight;
    unsigned int best_score;
    int i;
    int best_target;

    if (target < 0)
        return -1;
    actor = battle_roster_lookup_actor(target);
    if ((unsigned char)(pattern - 1) < 2 || pattern == 3 ||
        (unsigned char)(pattern - 8) < 2 || pattern == 10)
        return formation_target(actor);
    if ((unsigned char)(pattern - 5) < 2 || pattern == 11 || pattern == 12)
        return side ? 24 : 42;

    position = formation_target(actor);
    cross_weight = 1;
    square_weight = action != 0x3A;
    if (position < 38) {
        int index = position - 20;
        candidates = D_801F6B80[index];
    } else {
        int index = position - 38;
        candidates = D_801F6BCC[index];
    }
    best_score = 0;
    best_target = -1;
    for (i = 0; candidates[i] != 0xFF; i++) {
        unsigned int score = 0;
        if (candidates[i] < 47) {
            formation_position(candidates[i], &column, &row);
            actor = battle_roster_find_actor_at_position(column, row);
            if (ELIGIBLE_ACTOR(actor))
                score += cross_weight * 4;
            actor = battle_roster_find_actor_at_position(column - 1, row);
            if (ELIGIBLE_ACTOR(actor))
                score += cross_weight * 2;
            actor = battle_roster_find_actor_at_position(column + 1, row);
            if (ELIGIBLE_ACTOR(actor))
                score += cross_weight * 2;
            actor = battle_roster_find_actor_at_position(column, row - 1);
            if (ELIGIBLE_ACTOR(actor))
                score += cross_weight * 2;
            actor = battle_roster_find_actor_at_position(column, row + 1);
            if (ELIGIBLE_ACTOR(actor))
                score += cross_weight * 2;
            if (best_score < score) {
                best_score = score;
                best_target = candidates[i];
            }
        } else {
            formation_position(candidates[i], &column, &row);
            actor = battle_roster_find_actor_at_position(column, row);
            if (ELIGIBLE_ACTOR(actor))
                score += square_weight * 3;
            actor = battle_roster_find_actor_at_position(column - 1, row);
            if (ELIGIBLE_ACTOR(actor))
                score += square_weight * 3;
            actor = battle_roster_find_actor_at_position(column, row - 1);
            if (ELIGIBLE_ACTOR(actor))
                score += square_weight * 3;
            actor = battle_roster_find_actor_at_position(column - 1, row - 1);
            if (ELIGIBLE_ACTOR(actor))
                score += square_weight * 3;
            if (best_score < score) {
                best_score = score;
                best_target = candidates[i];
            }
        }
    }
    return best_target;
}
