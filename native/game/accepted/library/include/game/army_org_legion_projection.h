#ifndef GAME_ARMY_ORG_LEGION_PROJECTION_H
#define GAME_ARMY_ORG_LEGION_PROJECTION_H

#include "game/army_org.h"

typedef struct {
    s32 position[ARMY_ORG_LEGION_SQUAD_SLOTS];
} LegionSlotOrder;

extern LegionSlotOrder D_801EFAFC;

void army_org_project_roster_legion_slot(float *x, float *y, s32 legion_index, s32 slot_index);
void army_org_project_legion_slot_local(float *x, float *y, s32 legion_index, s32 slot_index);

#endif
