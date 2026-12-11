#ifndef OB64_GAME_CHARACTER_EQUIPMENT_H
#define OB64_GAME_CHARACTER_EQUIPMENT_H

#include "game/class_field_lookups.h"

typedef s8 (*EquipmentStatAdjustment)(u16 equipment_id);
typedef s8 (*AlternateEquipmentStatAdjustment)(s32 equipment_id);

typedef struct EquipmentAdjustmentTables {
    EquipmentStatAdjustment stat[6];
    EquipmentSelector class_equipment[4];
    EquipmentStatAdjustment repeated_stat[6];
    AlternateEquipmentStatAdjustment alternate[8];
} EquipmentAdjustmentTables;

extern EquipmentAdjustmentTables table_000dbcd0;
extern EquipmentSelector g_army_org_default_equipment_getters[];

u16 army_org_get_character_equipment(s32 table_mode, s32 character_index, s32 slot);
s16 army_org_sum_preview_stat_bonus(s32 table_mode, s32 character_index, s32 stat_index);
s16 army_org_sum_preview_resistance_bonus(s32 table_mode, s32 character_index, s32 stat_index);

#endif
