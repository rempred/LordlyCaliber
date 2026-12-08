#include "common/types.h"
#include "game/battle_dispatch_descriptor.h"
#include "game/battle_position_lookup.h"
#include "game/battle_record_flag.h"

typedef struct FormationOffset {
    int column;
    int row;
} FormationOffset;

typedef struct FormationSearch {
    int column;
    int row;
    BattleRosterRecord *pattern9_actors[10];
    BattleRosterRecord *pattern10_actors[10];
} FormationSearch;

extern const FormationOffset D_801F6A94[];
extern const FormationOffset D_801F6ABC[];
extern const FormationOffset D_801F6ADC[];
extern const u8 D_801F6B24[];
extern const u8 D_801F6B2C[];
extern const u8 D_801F6B34[];
extern const u8 D_801F6B3C[];
extern const u8 D_801F6B40[];
extern const u8 D_801F6B4C[];

extern void *battle_roster_lookup_actor(unsigned int actor_index);
extern int battle_roster_find_actor_index(void *actor);
extern unsigned int func_00022e60(void);

static inline void resolve_small_grid_position(int target, FormationSearch *search)
{
    if (target < 20) {
        BattleRosterRecord *actor = battle_roster_lookup_actor(target);
        int column = actor->formation_column;
        int row = actor->formation_row;
        search->column = column;
        search->row = row;
    } else {
        search->column = (target - 20) % 3;
        search->row = (target - 20) / 3;
    }
}

static inline void resolve_large_grid_position(int target, FormationSearch *search)
{
    if (target < 20) {
        BattleRosterRecord *actor = battle_roster_lookup_actor(target);
        int column = actor->formation_column;
        int row = actor->formation_row;
        search->column = column;
        search->row = row;
    } else if (target < 87) {
        search->column = (target - 47) % 4;
        search->row = (target - 47) / 4;
    } else {
        search->column = -1;
        search->row = -1;
    }
}

static inline void append_target(BattleDispatchDescriptor *packet, int actor_id, u8 weight_byte)
{
    packet->ids[packet->count] = actor_id;
    packet->bytes[packet->count] = weight_byte;
    packet->halfwords[packet->count] = 0;
    packet->count++;
}

void battle_expand_target_pattern(BattleDispatchDescriptor *packet, int pattern, int target)
{
    FormationSearch search;
    BattleRosterRecord *actor;
    unsigned int i;

    if (target < 0) {
        return;
    }

    if (target < 20) {
        int column;
        int row;
        actor = battle_roster_lookup_actor(target);
        column = actor->formation_column;
        row = actor->formation_row;
        search.column = column;
        search.row = row;
    } else if (target < 47) {
        resolve_small_grid_position(target, &search);
    } else {
        resolve_large_grid_position(target, &search);
    }

    switch (pattern) {
    case 1:
        actor = battle_roster_find_actor_at_position(search.column, search.row);
        if (!battle_actor_is_absent_or_has_flag_0(actor)) {
            packet->ids[packet->count] = battle_roster_find_actor_index(actor);
        } else {
            packet->ids[packet->count] = target;
        }
        packet->bytes[packet->count] = 0;
        packet->halfwords[packet->count] = 0;
        packet->count++;
        break;
    case 2:
        for (i = 0; i < 5; i++) {
            actor = battle_roster_find_actor_at_position(
                search.column + D_801F6A94[i].column,
                search.row + D_801F6A94[i].row);
            if (!battle_actor_is_absent_or_has_flag_0(actor)) {
                append_target(packet, battle_roster_find_actor_index(actor), D_801F6B24[i]);
            }
        }
        break;
    case 3:
        for (i = 0; i < 5; i++) {
            actor = battle_roster_find_actor_at_position(
                search.column + D_801F6A94[i].column,
                search.row + D_801F6A94[i].row);
            if (!battle_actor_is_absent_or_has_flag_0(actor)) {
                append_target(packet, battle_roster_find_actor_index(actor), D_801F6B2C[i]);
            }
        }
        break;
    case 5:
        for (i = 0; i < 9; i++) {
            actor = battle_roster_find_actor_at_position(
                search.column + D_801F6ADC[i].column,
                search.row + D_801F6ADC[i].row);
            if (!battle_actor_is_absent_or_has_flag_0(actor)) {
                append_target(packet, battle_roster_find_actor_index(actor), D_801F6B40[i]);
            }
        }
        break;
    case 6:
        for (i = 0; i < 9; i++) {
            actor = battle_roster_find_actor_at_position(
                search.column + D_801F6ADC[i].column,
                search.row + D_801F6ADC[i].row);
            if (!battle_actor_is_absent_or_has_flag_0(actor)) {
                append_target(packet, battle_roster_find_actor_index(actor), D_801F6B4C[i]);
            }
        }
        break;
    case 11:
        for (i = 0; i < 9; i++) {
            actor = battle_roster_find_actor_at_position(
                search.column + D_801F6ADC[i].column,
                search.row + D_801F6ADC[i].row);
            if (!battle_actor_is_absent_or_has_flag_0(actor)) {
                append_target(packet, battle_roster_find_actor_index(actor), 0);
            }
        }
        break;
    case 8:
        actor = battle_roster_find_actor_at_position(search.column, search.row);
        if (!battle_actor_is_absent_or_has_flag_0(actor)) {
            packet->ids[packet->count] = battle_roster_find_actor_index(actor);
        } else {
            packet->ids[packet->count] = target;
        }
        packet->bytes[packet->count] = 6;
        packet->halfwords[packet->count] = 0;
        packet->count++;
        break;
    case 9: {
        int candidate_count = 0;
        int draw;
        int total_weight;

        for (i = 0; i < 9; i++) {
            actor = battle_roster_find_actor_at_position(
                search.column + D_801F6ADC[i].column,
                search.row + D_801F6ADC[i].row);
            if (!battle_actor_is_absent_or_has_flag_0(actor)) {
                search.pattern9_actors[candidate_count++] = actor;
            }
        }
        total_weight = (candidate_count - 1) * 15 + 40;
        for (draw = 0; draw < 6; draw++) {
            int roll = (int)func_00022e60() % total_weight;

            if (roll < 40) {
                actor = search.pattern9_actors[0];
            } else {
                actor = search.pattern9_actors[1 + (roll - 40) / 15];
            }
            append_target(packet, battle_roster_find_actor_index(actor), 0);
        }
        break;
    }
    case 10: {
        int candidate_count = 0;
        int draw;
        int total_weight;

        for (i = 0; i < 9; i++) {
            actor = battle_roster_find_actor_at_position(
                search.column + D_801F6ADC[i].column,
                search.row + D_801F6ADC[i].row);
            if (!battle_actor_is_absent_or_has_flag_0(actor)) {
                search.pattern10_actors[candidate_count++] = actor;
            }
        }
        total_weight = (candidate_count - 1) * 15 + 40;
        for (draw = 0; draw < 6; draw++) {
            int roll = (int)func_00022e60() % total_weight;

            if (roll < 40) {
                actor = search.pattern10_actors[0];
            } else {
                actor = search.pattern10_actors[1 + (roll - 40) / 15];
            }
            append_target(packet, battle_roster_find_actor_index(actor), 0);
        }
        break;
    }
    case 4:
    case 7:
        if (target < 47) {
            for (i = 0; i < 5; i++) {
                actor = battle_roster_find_actor_at_position(
                    search.column + D_801F6A94[i].column,
                    search.row + D_801F6A94[i].row);
                if (!battle_actor_is_absent_or_has_flag_0(actor)) {
                    append_target(packet, battle_roster_find_actor_index(actor), D_801F6B34[i]);
                }
            }
        } else {
            for (i = 0; i < 4; i++) {
                actor = battle_roster_find_actor_at_position(
                    search.column + D_801F6ABC[i].column,
                    search.row + D_801F6ABC[i].row);
                if (!battle_actor_is_absent_or_has_flag_0(actor)) {
                    append_target(packet, battle_roster_find_actor_index(actor), D_801F6B3C[i]);
                }
            }
        }
        break;
    }
}
