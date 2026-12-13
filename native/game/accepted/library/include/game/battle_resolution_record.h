#ifndef OB64_GAME_BATTLE_RESOLUTION_RECORD_H
#define OB64_GAME_BATTLE_RESOLUTION_RECORD_H

#include "game/battle_roster_record.h"

/* The resolution loops reorder this entire nine-word record. */
typedef struct BattleResolutionRecord {
    BattleRosterRecord *actors[3];
    int agility_score;
    int formation_row;
    unsigned int unknown14[4];
} BattleResolutionRecord;

typedef char BattleResolutionRecordSizeCheck[sizeof(BattleResolutionRecord) == 0x24 ? 1 : -1];

void battle_build_row_action_order(BattleResolutionRecord *records);
void battle_prioritize_side_one_row(BattleResolutionRecord *records);
int func_00230A9C(BattleResolutionRecord *record, int *outTime);
int battle_try_resolve_combined_row_attack(BattleResolutionRecord *record, int *outTime);

#endif
