#include "game/ovl02_dialogue.h"

void func_000ea684(u8 terminator)
{
    u8 code;
    while ((code = *DIALOGUE->cursor) != 0) {
        if (func_00051450(code)) {
            DIALOGUE->cursor += 2;
        } else if (code != '@') {
            DIALOGUE->cursor++;
        } else {
            u8 *command = DIALOGUE->cursor;
            DIALOGUE->cursor += 2;
            code = command[1];
            switch (code) {
            case '<': case 'F': case 'T': case 'e': case 'f': case 't':
                DIALOGUE->cursor += 3;
                break;
            case 'w':
                DIALOGUE->cursor += 4;
                break;
            case '&':
                DIALOGUE->cursor += 2;
                break;
            case '!': case '%': case ':': case 'l': case 'z':
                DIALOGUE->cursor++;
                break;
            }
            if (code == terminator)
                break;
        }
    }
}
