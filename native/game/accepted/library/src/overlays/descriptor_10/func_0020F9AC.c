#include "game/army_records.h"
#include "game/battle_clash.h"

s32 func_0020F9AC(s32 id) {
    SquadRecord *sq = &g_squad_records[g_battle_side0_source.squad_index];
    s32 i;
    for (i = 0; i < 10; i++) {
        if (sq->items[i] == id) {
            return 1;
        }
    }
    return 0;
}
