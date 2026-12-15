#ifndef OB64_GAME_CLASS_FIELD_LOOKUPS_H
#define OB64_GAME_CLASS_FIELD_LOOKUPS_H

#include "common/types.h"

u8 class_get_movement_type(int primary_class_id, int secondary_class_id);
typedef u32 (*EquipmentSelector)(s32, s32);
extern const EquipmentSelector g_class_default_equipment_getters[];

u32 class_get_default_equipment_slot_0(s32 primary_class_id, s32 secondary_class_id);
u32 class_get_default_equipment_slot_1(s32 primary_class_id, s32 secondary_class_id);
u32 class_get_default_equipment_slot_2(s32 primary_class_id, s32 secondary_class_id);
u32 class_get_default_equipment_slot_3(s32 primary_class_id, s32 secondary_class_id);
const u8 *class_get_name(s32 primary_class_id, s32 secondary_class_id);
s32 class_get_row_attack_count(s32 primary_class_id, s32 secondary_class_id, s32 row_index);

#endif
