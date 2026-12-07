#include "game/ovl02_dialogue_inline.h"

extern u8 *D_8019EE30;
extern u8 D_8019EE34;

u16 func_000e9eb0(u8 *cursor)
{
    u16 count;
    u8 code;

    if (!cursor)
        return 0;
    count = 0;
    while ((code = *cursor++) != 0) {
        if (func_00051450(code)) {
            cursor++;
            count++;
        } else if (code == '{') {
            do {} while (*cursor++ != '}');
            count++;
        } else if (code == '@') {
            code = *cursor++;
            if (((code == 'n') | (code == 'c')) || ((code == '/') | (code == 0)))
                break;
            switch (code) {
            case '<': case 'F': case 'T': case 'e': case 'f': case 't':
                cursor += 3;
                break;
            case 'w':
                cursor += 4;
                break;
            case '%':
                count += func_000e9eb0(D_8018F440[*cursor++]);
                break;
            case '&': {
                s32 length = (u8)func_000e9eb0(D_8018F440[*cursor++]);
                s32 limit = *cursor - '0';
                if (limit < length) length = limit;
                count += length;
                cursor++;
                break;
            }
            case '!':
                count += abbreviated_length(D_8018F440[*cursor++]);
                break;
            case 'z':
                if (last_character(D_8018F440[*cursor++]))
                    count++;
                break;
            case ':':
                if (func_000e9eb0(D_8018F440[*cursor++]) >= 6)
                    count++;
                break;
            case 'l':
                cursor++;
                break;
            }
        } else {
            count++;
        }
        if (count >= DIALOGUE->columns)
            break;
    }
    D_8019EE34 = code;
    D_8019EE30 = cursor - (code == 0);
    return count;
}
