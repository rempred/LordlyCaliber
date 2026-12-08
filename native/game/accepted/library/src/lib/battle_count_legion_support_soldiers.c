#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/character_display_records.h"

extern const double D_801F6CD0;
extern u8 *battle_get_active_side_legion_desc(int side);
extern int func_0020D444(int hp, int max_hp);

int battle_count_legion_support_soldiers(int side)
{
    BattleSideSource *source;
    BattleSoldierPool *pool;
    LegionRecord *support;
    u8 *member;
    u8 *end;
    int total;

    if (side == 0) {
        source = &g_battle_side0_source;
        pool = &g_player_soldier_pool;
    } else {
        source = &g_battle_side1_source;
        pool = &g_scenario_soldier_pool;
    }

    support = (LegionRecord *)battle_get_active_side_legion_desc(side);
    if (support && support->squads[0] != source->squad_index &&
        __builtin_fabs((double)source->distance) < D_801F6CD0) {
        total = 0;
        member = D_801971F2[support->squads[0]].members;
        end = member + 5;
        do {
            int index = *member;
            /* Zero is an empty slot. Soldier IDs begin at 100. */
            if (index == 0) {
                continue;
            }
            if (index < 100) {
                continue;
            }
            index -= 100;
            if (pool->hp[index] && !(pool->status_flags[index] & 4)) {
                total += func_0020D444(pool->hp[index], pool->max_hp);
            }
        } while (++member < end);
        return total;
    }
    return 0;
}
