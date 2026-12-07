#include "game/ovl02_dialogue.h"

s32 func_000ea7d8(void)
{
    u8 *cursor = DIALOGUE->cursor;
    s32 maximum = 0;
    u8 code;
    while ((code = *cursor++) != 0) {
        if (func_00051450(code)) {
            cursor++;
        } else if (code == '@') {
            code = *cursor++;
            switch (code) {
            case '<': case 'F': case 'T': case 'e': case 'f': case 't':
                cursor += 3;
                break;
            case 'w':
                cursor += 4;
                break;
            case '&':
                cursor += 2;
                break;
            case '!': case '%': case ':': case 'l': case 'z':
                cursor++;
                break;
            }
            if (code == '#')
                break;
            if ((u8)(code - '1') < 9) {
                code -= '0';
                if (maximum < code)
                    maximum = code;
            }
        }
    }
    return maximum;
}
