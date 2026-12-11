#ifndef OB64_GAME_ARMY_ORG_FORMATION_ROWS_H
#define OB64_GAME_ARMY_ORG_FORMATION_ROWS_H

#include "game/army_org.h"

typedef u8 (*ArmyOrgRowAttackSelector)(s32 primary_class, s32 secondary_class);

typedef struct {
    ArmyOrgRowAttackSelector attack_for_row[3];
    u8 rows[4][ARMY_ORG_SQUAD_FORMATION_SLOTS];
    u8 remaining[16];
} ArmyOrgFormationRows;

extern const ArmyOrgFormationRows data_000dbdd8;

#endif
