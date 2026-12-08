#include "common/types.h"
#include "game/character_record.h"
#include "game/chapter_card.h"

extern u8 *D_801F0B90;
extern u8 *D_801F36C0;
extern u8 D_80210258[];
extern u8 D_80213648[];
extern s8 (*D_80213054[])(u16 equipment_id);

void func_00151318(s32 x, s32 y, s32 value, s32 format);
void func_00151F40(s32 x, s32 y, s32 tile);
void func_001520E0(void *palette, void *image, u16 width, u16 height, u16 mode);
void func_00152C6C(u8 record_pool, u8 member_index, u8 *primary_class, u8 *secondary_class);
u16 func_00152CD8(u8 record_pool, u8 member_index, u8 equipment_slot);

static __inline__ s16 EquipmentStatBonus(u8 record_pool, s32 member_index, u8 bonus_index)
{
    u8 primary_class;
    u8 secondary_class;
    s16 equipment_bonus = 0;
    s32 equipment_slot;

    func_00152C6C(record_pool, member_index, &primary_class, &secondary_class);
    for (equipment_slot = 1; equipment_slot < 5; equipment_slot++) {
        equipment_bonus += (s8)D_80213054[bonus_index](func_00152CD8(record_pool, member_index, equipment_slot));
    }
    return equipment_bonus;
}

#define DRAW_EQUIPPED_STAT(field, bonus_index, y_offset) { \
    s16 adjusted_stat = EquipmentStatBonus(record_pool, bounded_index, bonus_index) + record->field; \
    if (adjusted_stat >= 1000) { \
        adjusted_stat = 999; \
    } \
    func_00151318(x + 0x18, y + (y_offset), adjusted_stat, -3); \
}

/* Draw the equipment-adjusted character stats in the detail panel. */
void func_001541C0(s32 x, s32 y, u8 record_pool, s32 member_index)
{
    s32 image_mode = 2;
    CombatDrawCommand *setup_command;
    u8 raw_index = member_index;

    func_001520E0(D_801F36C0 + 0x3A0, D_801F0B90 + 0x2F48, 0x20, 0x30, image_mode);
    func_00151F40(x, y - 1, 0xE);
    setup_command = gTitleCardDisplayListCursor++;
    setup_command->first = 0xDE000000;
    setup_command->second = (u32)D_80213648;
    func_001520E0(D_80210258, D_801F0B90 + 0x948, 0x40, 0x40, image_mode);

    if (raw_index != 0xFF) {
        s32 bounded_index = member_index & -(raw_index < 100U);
        CharacterRecord *record;

        if (record_pool == 0) {
            record = &g_player_character_records[(u8)bounded_index].record;
        } else {
            record = &g_scenario_character_records[(u8)bounded_index];
        }
        DRAW_EQUIPPED_STAT(strength, 0, 0)
        DRAW_EQUIPPED_STAT(vitality, 1, 8)
        DRAW_EQUIPPED_STAT(intelligence, 2, 0x10)
        DRAW_EQUIPPED_STAT(mentality, 3, 0x18)
        DRAW_EQUIPPED_STAT(agility, 4, 0x20)
        DRAW_EQUIPPED_STAT(dexterity, 5, 0x28)
    }
}
