#include "common/types.h"

extern s32 func_00051450(u8 code);

u8 *func_000e9440(u8 *text)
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
