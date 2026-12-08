#ifndef OB64_GAME_CLASS_FIELD_LOOKUPS_H
#define OB64_GAME_CLASS_FIELD_LOOKUPS_H

#include "common/types.h"

extern u8 class_get_movement_type(s32 primary_class, s32 alternate_class);
typedef u32 (*EquipmentSelector)(s32, s32);
extern EquipmentSelector g_class_default_equipment_getters[];

extern u32 class_get_default_equipment_slot_0(s32 primary_class, s32 alternate_class);
extern u32 class_get_default_equipment_slot_1(s32 primary_class, s32 alternate_class);
extern u32 class_get_default_equipment_slot_2(s32 primary_class, s32 alternate_class);
extern u32 class_get_default_equipment_slot_3(s32 primary_class, s32 alternate_class);
extern const u8 *class_get_name(s32 primary_class, s32 alternate_class);
extern s32 class_get_row_attack_count(s32 primary_class, s32 alternate_class, s32 selector);

/* Keep the address spellings used by the accepted relocations. */
extern u8 func_0016DBD8(s32 primary_class, s32 alternate_class);
extern u32 D_8016DF88(s32 primary_class, s32 alternate_class);
extern u32 D_8016DFDC(s32 primary_class, s32 alternate_class);
extern u32 D_8016E030(s32 primary_class, s32 alternate_class);
extern u32 D_8016E084(s32 primary_class, s32 alternate_class);
extern const u8 *D_8016E1DC(s32 primary_class, s32 alternate_class);
extern s32 D_8016E338(s32 primary_class, s32 alternate_class, s32 selector);

extern u32 func_8016DF88(s32 primary_class, s32 alternate_class);
extern u32 func_8016DFDC(s32 primary_class, s32 alternate_class);
extern u32 func_8016E030(s32 primary_class, s32 alternate_class);
extern u32 func_8016E084(s32 primary_class, s32 alternate_class);
extern const u8 *func_8016E1DC(s32 primary_class, s32 alternate_class);

#endif
