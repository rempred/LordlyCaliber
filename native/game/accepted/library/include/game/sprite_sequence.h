#ifndef OB64_GAME_SPRITE_SEQUENCE_H
#define OB64_GAME_SPRITE_SEQUENCE_H

#include "common/types.h"

typedef struct {
    u8 opcode, operand;
} SpriteCommand;

typedef struct {
    const SpriteCommand *commands;
    s16 cursor, x, y;
    u8 repeat, level, field0c, frame, delay, flags;
} SpriteSequence;

s32 func_0006e660(SpriteSequence *sequence);

#endif
