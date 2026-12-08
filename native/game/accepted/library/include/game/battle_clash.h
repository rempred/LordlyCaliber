#ifndef OB64_GAME_BATTLE_CLASH_H
#define OB64_GAME_BATTLE_CLASH_H

#include "common/types.h"

/* Per-side clash source descriptor (0x0C bytes at 0x801976DC and 0x801976E8).
 * flags bits: 0x01 = active legion support, 0x02 = unit flag 0x20000,
 * 0x04 = unit flag 0x1000, 0x08 = terrain defense bonus. */
typedef struct BattleSideSource {
    u8 squad_index;
    u8 flags;
    u8 pad_02[2];
    float angle;
    float distance;
} BattleSideSource;

/* Active battle clash descriptor (0x1C bytes at 0x801976D8). */
typedef struct BattleClashDescriptor {
    u8 flags;
    u8 terrain;
    u8 hour;
    u8 pad_03;
    BattleSideSource side0;
    BattleSideSource side1;
} BattleClashDescriptor;

/* Soldier HP and status pool (0x16C bytes at 0x80190F80 and 0x801953F0).
 * Soldier member indices 100..219 map to slot [member_index - 100]:
 *   hp[member_index - 100]           is at +0x04 + (member_index - 100) * 2 (= member_index * 2 - 0xC4),
 *   status_flags[member_index - 100] is at +0xF4 + (member_index - 100)     (= member_index + 0x90).
 * Pre-biased bases g_player_soldier_hp_table (0x80190EBC) and D_80191010
 * address hp[] and status_flags[] directly by 100-based member_index. */
typedef struct BattleSoldierPool {
    u8 total_count;
    u8 reserve_count;
    u16 max_hp;
    u16 hp[120];
    u8 status_flags[120];
} BattleSoldierPool;

typedef char BattleSideSource_size[(sizeof(BattleSideSource) == 0x0C) ? 1 : -1];
typedef char BattleClashDescriptor_size[(sizeof(BattleClashDescriptor) == 0x1C) ? 1 : -1];
typedef char BattleSoldierPool_size[(sizeof(BattleSoldierPool) == 0x16C) ? 1 : -1];

extern BattleClashDescriptor g_battle_clash_descriptor;
extern BattleSideSource g_battle_side0_source;
extern BattleSideSource g_battle_side1_source;
extern BattleSoldierPool g_player_soldier_pool;
extern BattleSoldierPool g_scenario_soldier_pool;

#endif
