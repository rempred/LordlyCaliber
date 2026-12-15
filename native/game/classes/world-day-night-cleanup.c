#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/character_record.h"
#include "world_day_night_config.h"

extern s32 soldier_rank(s32 side, s32 member);
extern void inventory_recount_equipped(void);

void restore_world_roster(void)
{
    u32 i, total = 0, count = 0, third, avg;
    CharacterRecord56 *member = g_player_character_records + 1;
    CharacterRecord *soldier = &g_player_character_records[0].record;
    for (i = 0; i < 10; ++i)
        g_legion_records[i].flags &= 1;
    for (i = 0; i < SQUAD_RECORD_COUNT; ++i)
        g_squad_records[i].flags &= 3;

    for (i = PLAYER_CHARACTER_TABLE_COUNT - 1; i; --i, ++member) {
        CharacterRecord *row = &member->record;
        if (row->primary_class_id) {
#if LC_WORLD_REVERT_COUNT > 0
            const u8 *rp = lc_world_revert_pairs;
            const u8 *end = rp + LC_WORLD_REVERT_COUNT * 2;
            do {
                u32 f = rp[0], t = rp[1];
                rp += 2;
                if (row->secondary_class_id == f)
                    row->secondary_class_id = t;
                if (row->primary_class_id == f)
                    row->primary_class_id = t;
            } while (rp != end);
#endif
            if (row->hp)
                row->hp = row->max_hp;
            row->fatigue = 0;
            row->status_flags &= CHARACTER_STATUS_SQUAD_LEADER;
            total += row->level;
            count++;
        }
    }

    avg = count ? total / count : 0;
    character_init_stats_to_level(soldier, avg);
    third = soldier->hp / 3;
    g_player_soldier_pool.max_hp = soldier->max_hp;
    for (i = PLAYER_CHARACTER_TABLE_COUNT; i != PLAYER_CHARACTER_TABLE_COUNT + 120; ++i) {
        u32 rank = (u8)soldier_rank(0, i);
        u16 hp = soldier->max_hp;
        if (rank < 3)
            hp = third * rank;
        g_player_soldier_pool.hp[i - PLAYER_CHARACTER_TABLE_COUNT] = hp;
        g_player_soldier_pool.status_flags[i - PLAYER_CHARACTER_TABLE_COUNT] = 0;
    }
    inventory_recount_equipped();
}
