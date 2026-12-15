#ifndef GAME_BATTLE_ATTACK_OPTION_H
#define GAME_BATTLE_ATTACK_OPTION_H

#include "common/types.h"

typedef struct Opt1F {
    u8 unk0[4];
    s16 flag;
} Opt1F;

/* The first two bytes have their own label. The zero-length array marks
 * the start of the six options split across the adjoining data symbols. */
typedef union {
    u8 descriptor[2];
    Opt1F options[0];
} BattleOptionTable;

extern BattleOptionTable D_801CE900;

#endif
