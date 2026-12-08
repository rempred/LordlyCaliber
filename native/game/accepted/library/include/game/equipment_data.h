#ifndef OB64_GAME_EQUIPMENT_DATA_H
#define OB64_GAME_EQUIPMENT_DATA_H

#include "common/types.h"

/* Resident equipment table entry (0x8018C40C, stride 0x20). */
typedef struct EquipmentRecord {
    s8 *name;
    u8 category;
    u8 element;
    u8 rank;
    u8 pad_07;
    u16 price;
    u8 strength;
    u8 intelligence;
    u8 agility;
    u8 dexterity;
    u8 vitality;
    u8 mentality;
    s8 luck;
    s8 physical_resist;
    s8 air_resist;
    s8 fire_resist;
    s8 earth_resist;
    s8 water_resist;
    s8 virtue_resist;
    s8 bane_resist;
    u8 growth[2];
    u8 flags;
    u8 inflict;
    u8 protect;
    u8 pad_1D[3];
} EquipmentRecord;

/* Resident consumable/key item table entry (0x8018E6CC, stride 0x0C). */
typedef struct ItemRecord {
    s8 *name;
    u8 field_04[2];
    u16 price;
    u8 field_08[4];
} ItemRecord;

/* Resident attack table entry (0x8018AA7C, stride 0x10). */
typedef struct AttackRecord {
    char *name;
    u8 category;
    u8 element;
    u8 field_06[0x0A];
} AttackRecord;

typedef char EquipmentRecord_size[(sizeof(EquipmentRecord) == 0x20) ? 1 : -1];
typedef char ItemRecord_size[(sizeof(ItemRecord) == 0x0C) ? 1 : -1];
typedef char AttackRecord_size[(sizeof(AttackRecord) == 0x10) ? 1 : -1];

extern EquipmentRecord g_equipment_table[];
extern AttackRecord g_attack_table[];

/* Direct-address table views for functions with zero symbol relocations. */
#define EQUIPMENT_TABLE ((EquipmentRecord *)0x8018C40CU)
#define ITEM_TABLE ((ItemRecord *)0x8018E6CCU)
#define ATTACK_TABLE ((AttackRecord *)0x8018AA7CU)

s8 *equipment_get_name(s32 equipment_id);
u8 equipment_get_category(s32 equipment_id);
s32 equipment_get_element(s32 equipment_id);
u16 equipment_get_price(s32 equipment_id);
s8 equipment_get_luck_bonus(s32 equipment_id);

s8 equipment_get_strength_bonus(u16 equipment_id);
s8 equipment_get_vitality_bonus(u16 equipment_id);
s8 equipment_get_intelligence_bonus(u16 equipment_id);
s8 equipment_get_mentality_bonus(u16 equipment_id);
s8 equipment_get_agility_bonus(u16 equipment_id);
s8 equipment_get_dexterity_bonus(u16 equipment_id);

s8 equipment_get_physical_resistance_bonus(s32 equipment_id);
s8 equipment_get_air_resistance_bonus(s32 equipment_id);
s8 equipment_get_fire_resistance_bonus(s32 equipment_id);
s8 equipment_get_earth_resistance_bonus(s32 equipment_id);
s8 equipment_get_water_resistance_bonus(s32 equipment_id);
s8 equipment_get_virtue_resistance_bonus(s32 equipment_id);
s8 equipment_get_bane_resistance_bonus(s32 equipment_id);

u32 equipment_get_hp_growth_bonus(s32 equipment_id);
s32 equipment_get_intelligence_growth_bonus(s32 equipment_id);
s32 equipment_get_agility_growth_bonus(s32 equipment_id);
u32 equipment_get_dexterity_growth_bonus(s32 equipment_id);
s32 equipment_get_vitality_growth_bonus(s32 equipment_id);
s32 equipment_get_mentality_growth_bonus(s32 equipment_id);
s32 equipment_get_luck_growth_bonus(s32 equipment_id);

s32 equipment_find_weapon(s32 slot0, s32 slot1, s32 slot2, s32 slot3);
s32 equipment_find_spellbook(u16 slot0, u16 slot1, u16 slot2, u16 slot3);

s8 *item_get_name(s32 item_id);

char *attack_get_name(s32 attack_id);
s32 attack_get_category(s32 attack_id);
u8 attack_get_effective_element(s32 attack_id, s32 slot0, s32 slot1, s32 slot2, u16 slot3);

#endif
