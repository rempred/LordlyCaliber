#include "game/army_records.h"
#include "game/battle_clash.h"

inline s32 func_0027a020(s16 slot) {
    SquadRecord *sq = &g_squad_records[g_battle_side0_source.squad_index];
    u8 m = sq->members[slot];
    if (m < 100) {
        return 0;
    }
    return m - 99;
}
