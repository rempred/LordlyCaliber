#ifndef OB64_GAME_BATTLE_PREDICATES_H
#define OB64_GAME_BATTLE_PREDICATES_H

#include "game/battle_roster_record.h"

/* These access the complete scene roster row returned by battle_roster_lookup_actor.
 * Like the adjacent battle_record_flag.h accessors, the boundary accepts
 * the callers' distinct local row views. The implementations use the
 * established roster fields; this does not equate those local C types.
 * Predicate names retain unresolved gameplay meaning. */
int battle_actor_has_flag_12(void *record);
int battle_actor_secondary_class_is_45_to_48(void *record);
int battle_actor_has_flag_5(void *record);
int battle_actor_has_flag_4(void *record);
int battle_actor_has_equipment_category_14_or_15(void *record);
int battle_formation_compare_columns_by_side(void *first, void *second);
int battle_select_target_by_recoverable_hp_ratio(void *record);

#endif
