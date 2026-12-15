#ifndef GAME_STAGE_MAP_ENCOUNTER_CHOICES_H
#define GAME_STAGE_MAP_ENCOUNTER_CHOICES_H

#include "common/types.h"

typedef struct {
    u8 kind[30];
    u8 choices[46][20];
    u8 padding[2];
} StageMapEncounterChoices;

extern const StageMapEncounterChoices D_801ED760;

#endif
