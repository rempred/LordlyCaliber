/*
 * Adjust a new character's max HP, six core stats and luck with random
 * rolls and one row of D_801D7B98. Refill HP to the new maximum.
 */
#include "game/loader_2447a0_entries.h"
#include "game/character_record.h"

typedef struct { s8 offset[4][8]; } StatOffsets;
extern const StatOffsets D_801D7B98;
extern u8 func_0004890C(u8 selector);

static inline u32 cap_stat(double value)
{
    if (value > 999.0) return 999;
    return (u32)value;
}

#define ADJUST_STAT(field, column, scale) { \
    double value; \
    gain = func_00248A3C(scale) + (scale) + offsets.offset[group][column]; \
    current = character->record.field; \
    value = current + gain; \
    character->record.field = cap_stat(value); \
}

static inline u32 cap_luck(double value)
{
    if (value > 100.0) return 100;
    return (u32)value;
}

void func_00248C20(CharacterRecord56 *character)
{
    StatOffsets offsets = D_801D7B98;

    u8 group;
    double luck, gain, current;

    if (!character->record.primary_class_id || (u32)(character->record.primary_class_id - 0x54) < 2)
        return;
    group = func_0004890C(0);
    ADJUST_STAT(max_hp, 0, 5.0);
    character->record.hp = character->record.max_hp;
    ADJUST_STAT(strength, 1, 3.5);
    ADJUST_STAT(vitality, 2, 3.5);
    ADJUST_STAT(intelligence, 3, 3.5);
    ADJUST_STAT(mentality, 4, 3.5);
    ADJUST_STAT(agility, 5, 3.5);
    ADJUST_STAT(dexterity, 6, 3.5);
    gain = func_00248A3C(5.0) + 5.0 + offsets.offset[group][7];
    current = character->record.luck;
    luck = current + gain;
    if (luck < 0.0) character->record.luck = 0;
    else character->record.luck = cap_luck(luck);
}
