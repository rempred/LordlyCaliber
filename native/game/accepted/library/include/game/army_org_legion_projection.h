#ifndef GAME_ARMY_ORG_LEGION_PROJECTION_H
#define GAME_ARMY_ORG_LEGION_PROJECTION_H

#include "game/army_org.h"

typedef struct {
    s32 position[ARMY_ORG_LEGION_SQUAD_SLOTS];
} LegionSlotOrder;

extern LegionSlotOrder D_801EFAFC;

void func_000b3830(float *x, float *y, s32 legion_index, s32 slot_index);
void func_000b4428(float *x, float *y, s32 legion_index, s32 slot_index);

#endif
