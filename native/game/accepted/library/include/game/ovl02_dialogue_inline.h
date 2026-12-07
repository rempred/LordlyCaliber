#ifndef OB64_GAME_OVL02_DIALOGUE_INLINE_H
#define OB64_GAME_OVL02_DIALOGUE_INLINE_H

#include "game/ovl02_dialogue.h"

static inline u8 *last_character(u8 *text)
{
    u16 step;
    u16 characters;
    u8 *previous;
    u8 code;

    if (!text)
        return 0;
    step = 0;
    characters = 0;
    for (;;) {
        previous = text;
        text += step;
        code = *text;
        if (code == 0)
            return characters < 2 ? 0 : previous;
        step = 1;
        if (func_00051450(code))
            step = 2;
        characters++;
    }
}

static inline s32 abbreviated_length(u8 *text)
{
    switch (func_000e9eb0(text)) {
    case 0: return 0;
    case 1:
    case 2: return 1;
    case 3: return 2;
    case 4: return 3;
    default: return 4;
    }
}

#endif
