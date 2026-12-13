#ifndef LC_BATTLE_MEMBERS_H
#define LC_BATTLE_MEMBERS_H
#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/character_record.h"
#include "member.h"

extern u16 lc_battle_session_flags;
extern const u8 lc_formation_remaps[3][12];

static inline u16 *soldier_hp(BattleSoldierPool *pool, unsigned int member)
{
    if (pool == &g_player_soldier_pool) return &pool->hp[member - 100];
    return &lc_enemy_soldier_hp[member];
}

static inline u8 *soldier_status(BattleSoldierPool *pool, unsigned int member)
{
    if (pool == &g_player_soldier_pool) return &pool->status_flags[member - 100];
    return &lc_enemy_soldier_state[member];
}
#endif
