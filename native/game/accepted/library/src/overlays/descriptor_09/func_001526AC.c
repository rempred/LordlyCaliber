#include "game/character_record.h"
#include "game/character_equipment.h"

extern AlternateEquipmentStatAdjustment D_80213088;
extern u8 D_8016D3A4(s32 primary_class_id, s32 secondary_class_id);
extern s16 func_00152BB4(s32 record_pool, s32 member_index, s32 stat_index);
extern void func_00152C6C(u8 record_pool, u8 member_index, u8 *primary_class, u8 *secondary_class);
extern u16 func_00152CD8(u8 record_pool, u8 member_index, u8 equipment_slot);

static inline s16 equipment_class_adjustment(u8 record_pool, u8 member_index)
{
    u8 primary_class;
    u8 secondary_class;
    s16 adjustment = 0;
    s32 slot;

    func_00152C6C(record_pool, member_index, &primary_class, &secondary_class);
    for (slot = 1; slot < 5; slot++) {
        adjustment += D_80213088(func_00152CD8(record_pool, member_index, slot));
    }
    return adjustment;
}

u16 func_001526AC(u8 record_pool, s32 member_index)
{
    CharacterRecord *record;
    u8 raw_index = member_index;
    u8 index = raw_index < 100 ? raw_index : 0;
    u8 primary_class;
    u8 secondary_class;
    float vitality;
    float strength;
    float class_coefficient;
    s16 equipment_adjustment;
    float value;
    float class_adjustment;

    if (record_pool == 0) {
        record = &g_player_character_records[index].record;
    } else {
        record = &g_scenario_character_records[index];
    }
    primary_class = record->primary_class_id;
    secondary_class = record->secondary_class_id;
    vitality = record->vitality + func_00152BB4(record_pool, index, 1);
    strength = record->strength + func_00152BB4(record_pool, index, 0);
    class_coefficient = D_8016D3A4(primary_class, secondary_class);
    equipment_adjustment = equipment_class_adjustment(record_pool, index);

    value = class_coefficient / 20.0f * (vitality + 25.0f) / 25.0f
        * (strength + 100.0f) / 100.0f;
    class_adjustment = g_class_records[record->secondary_class_id].physical_resistance
        + equipment_adjustment;
    return value * (class_adjustment + 50.0f) / 75.0f;
}
