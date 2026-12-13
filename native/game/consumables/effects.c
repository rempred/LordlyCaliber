/* Maintained adaptation of accepted func_00041098.c. The original C remains in
 * game/accepted/library. Preserve query/apply semantics and special-pool caps;
 * consolidate the six identical stat cases and read authored parameters as data.
 * Parameter order is the catalog's five magnitudes followed by five min/width
 * pairs. This is modified-game C, not a claim of matching retail instructions. */
#include "game/battle_clash.h"
#include "game/character_record.h"
extern const u16 lc_effect_parameters[15];
extern s32 rand(void);

static u16 *item_stat(CharacterRecord *row, unsigned index);

s32 func_00041098(u8 apply, s32 value, u16 item, u8 target) {
    CharacterRecord *character = &g_player_character_records[target].record;
    u16 amount;
    s32 current, maximum, parameter;
    u16 *stat;
    u8 *byte_stat;
    if (item >= 1 && item <= 3) {
        amount = lc_effect_parameters[item - 1];
        if (apply) {
            if (target >= 100) {
                u16 step = g_player_soldier_pool.max_hp / 3U;
                s32 segment_size = (u16)(g_player_soldier_pool.max_hp / 3U);
                s16 remaining = g_player_soldier_pool.hp[target - 100];
                s16 count = 0;
                u16 limit;
                if (!step)
                    return amount;
                while (remaining > 0) {
                    remaining -= step;
                    count++;
                }
                if (count >= 4)
                    count = 3;
                if ((u32)(u8)count >= 3)
                    limit = g_player_soldier_pool.max_hp;
                else
                    limit = segment_size * (u8)count;
                if (limit < g_player_soldier_pool.hp[target - 100] + amount)
                    g_player_soldier_pool.hp[target - 100] = limit;
                else
                    g_player_soldier_pool.hp[target - 100] += amount;
            } else if (character->hp != 0) {
                if (character->max_hp < character->hp + value)
                    character->hp = character->max_hp;
                else
                    character->hp += value;
            }
        }
        return amount;
    }
    if (item == 4 || item == 5) {
        amount = lc_effect_parameters[item - 1];
        if (apply && target < 100) {
            if (character->fatigue - value < 0)
                character->fatigue = 0;
            else
                character->fatigue -= value;
        }
        return amount;
    }
    if (item == 6) {
        if (apply) {
            if (target >= 100)
                g_player_soldier_pool.status_flags[target - 100] &= 0xFB;
            else
                character->status_flags &= 0xFB;
        }
        return 0;
    }
    if (item == 7) {
        maximum = character->max_hp;
        if (apply) {
            if (maximum >= character->hp + value)
                character->hp += value;
            else
                character->hp = character->max_hp;
            character->status_flags &= 0xFB;
        }
        return maximum;
    }
    if (item == 9) {
        if (!apply) {
            rand();
            return 1;
        }
        character_apply_level_up(character);
        return 0;
    }
    if (item < 10 || item > 19)
        return 0;
    if (item == 10) {
        parameter = 5;
        stat = &character->max_hp;
    } else if (item <= 16) {
        parameter = 7;
        stat = item_stat(character, item - 11);
    } else
        parameter = 9 + (item - 17) * 2;
    if (!apply)
        return rand() % (s32)lc_effect_parameters[parameter + 1] +
               (s16)lc_effect_parameters[parameter];
    if (item <= 16) {
        current = *stat;
        maximum = 999;
    } else {
        byte_stat = item == 19 ? &character->luck : &character->alignment;
        current = *byte_stat;
        maximum = 100;
    }
    current += (s16)value;
    if (current > maximum)
        current = maximum;
    else if (current < 0)
        current = 0;
    if (item <= 16)
        *stat = current;
    else
        *byte_stat = current;
    return 0;
}

static u16 *item_stat(CharacterRecord *row, unsigned index) {
    if (index == 0)
        return &row->strength;
    if (index == 1)
        return &row->vitality;
    if (index == 2)
        return &row->intelligence;
    if (index == 3)
        return &row->mentality;
    if (index == 4)
        return &row->agility;
    return &row->dexterity;
}
