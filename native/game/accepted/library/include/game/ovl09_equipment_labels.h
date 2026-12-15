#ifndef OB64_GAME_OVL09_EQUIPMENT_LABELS_H
#define OB64_GAME_OVL09_EQUIPMENT_LABELS_H

#include "game/character_equipment.h"

/* One based categories use the last resistance callback as the address for index zero. */
typedef struct {
    AlternateEquipmentStatAdjustment bane_bonus;
    const char *labels[25];
} StageEquipmentLabels;

extern const StageEquipmentLabels D_802130A0;

#endif
