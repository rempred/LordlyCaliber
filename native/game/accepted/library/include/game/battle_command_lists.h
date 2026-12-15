#ifndef OB64_GAME_BATTLE_COMMAND_LISTS_H
#define OB64_GAME_BATTLE_COMMAND_LISTS_H

#include "common/types.h"
#include "game/combat_draw_commands.h"

/* The BGM scans extend past the 24-byte starts and into the first setup list. */
typedef union {
    struct {
        u8 first[24];
        u8 second[24];
        CombatDrawCommand setup[3][7];
    } tables;
    u8 bytes[216];
} BattleCommandLists;

extern BattleCommandLists D_801E5AC0;

#endif
