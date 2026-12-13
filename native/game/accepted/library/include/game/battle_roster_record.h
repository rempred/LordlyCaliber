#ifndef OB64_GAME_BATTLE_ROSTER_RECORD_H
#define OB64_GAME_BATTLE_ROSTER_RECORD_H

#include "game/battle_roster_types.h"

void battle_show_class_change_message(BattleRosterRecord *actor, BattleRosterRecord *replacement_actor);
int battle_actor_secondary_class_is_71_or_72(BattleRosterRecord *record);
BattleRosterRecord *battle_roster_find_first_side_one_with_flag_9(void);
BattleRosterRecord *battle_roster_find_first_side_zero_with_flag_9(void);
int battle_actor_limit_hp_gain(void *record, int amount);
void battle_roster_setup_actor_at_formation_position(BattleRosterRecord *record, int mode);
void battle_roster_init_actor_from_army_member(BattleRosterRecord *actor, int member_index);
int battle_actor_scaled_distance_from_center_row(BattleRosterRecord *actor, int divisor);
void battle_roster_init_actor_from_scenario_member(BattleRosterRecord *actor, int member_index);

/* The assembler helpers write and consume a caller-owned array of roster rows. */
int battle_collect_column_target_candidates(BattleRosterRecord **out, int start, int column);
BattleRosterRecord *battle_select_candidate_by_targeting_mode(BattleRosterRecord *source, BattleRosterRecord **rows, int count);

int battle_select_front_row_first_target_index(BattleRosterRecord *source);
int battle_select_kind_1_target_index(BattleRosterRecord *source);
int battle_select_rear_row_first_target_index(BattleRosterRecord *source);
void battle_schedule_and_apply_secondary_class_change(BattleRosterRecord *actor, int time, int new_class);
int battle_compute_accuracy_power(BattleRosterRecord *actor);
int battle_compute_attack_amount(BattleRosterRecord *actor, BattleRosterRecord *target, float power, int secondary, int fixed_amount, int flags);
int battle_actor_roll_luck_advantage(BattleRosterRecord *source, BattleRosterRecord *target);

int battle_actor_compute_approach_time(BattleRosterRecord *actor, int x0, int z0, int x1, int z1);
int battle_actor_compute_target_approach_time(BattleRosterRecord *actor, BattleRosterRecord *target, int x, int z);
int battle_actor_compute_return_time(BattleRosterRecord *actor, int x0, int z0, int x1, int z1);
int battle_actor_resolve_approach_attack(BattleRosterRecord *source, int *outWord);

int battle_resolve_single_attack_amount(BattleRosterRecord *actor, BattleRosterRecord *target, int c, int d, int e);
int battle_compute_unblocked_weapon_inflict_mask(void *source, void *target);
int battle_effect_passes_protection_check(int effect, void *record);
void battle_roster_change_actor_secondary_class(void *actor_record, int new_secondary_class_id);
int battle_actor_compute_target_return_time(BattleRosterRecord *actor, BattleRosterRecord *target, int formation_column, int formation_row, int x, int z);
int cutscene_create_roster_actor_bodies(int *slots, BattleRosterRecord *actor, int actor_index, int flip,
                  int primary_class_id, int secondary_class_id, unsigned char seen_leader);

/* Read equipment-derived element, falling back to the roster element byte. */
int battle_actor_resolve_equipment_element(void *record);

#endif
