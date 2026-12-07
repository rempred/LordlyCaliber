#include "game/ovl02_dialogue_inline.h"


u16 func_000e9528(u8 *text)
{
    u8 *insertion = 0;
    u16 column = 0, lines = 1, maximum = 1;
    u8 limit = 0, used = 0;
    u8 code;

    for (;;) {
        if (insertion) {
            if ((code = *insertion) == 0) {
                insertion = 0;
            } else {
                if (func_00051450(code)) {
                    if (++column > DIALOGUE->columns) { column = 1; lines++; }
                    insertion += 2;
                } else {
                    if (++column > DIALOGUE->columns) { column = 1; lines++; }
                    insertion++;
                }
                if (++used >= limit)
                    insertion = 0;
                continue;
            }
        }
        code = *text;
        if (code == 0)
            break;
        if (func_00051450(code)) {
            text += 2;
            if (++column > DIALOGUE->columns) { column = 1; lines++; }
        } else if (code != '@') {
            if (++column > DIALOGUE->columns) { column = 1; lines++; }
            text++;
        } else {
            text++;
            switch (*text++) {
            case '/': case 'c':
                if (maximum < lines) maximum = lines;
                column = 0;
                lines = 1;
                break;
            case 'n':
                column = 100;
                if (column > DIALOGUE->columns) { column = 0; lines++; }
                break;
            case '%':
                insertion = D_8018F440[*text++];
                limit = 99;
                used = 0;
                break;
            case '&':
                insertion = D_8018F440[*text++];
                limit = *text++;
                used = 0;
                break;
            case '!':
                insertion = D_8018F440[*text++];
                limit = abbreviated_length(insertion);
                if (limit == 0) insertion = 0;
                used = 0;
                break;
            case 'z':
                insertion = last_character(D_8018F440[*text++]);
                limit = 99;
                used = 0;
                break;
            case ':':
                if (func_000e9eb0(D_8018F440[*text++]) >= 6) {
                    insertion = D_8019E190.insertion;
                    limit = 99;
                    used = 0;
                }
                break;
            case '<': case 'F': case 'T': case 'e': case 'f': case 't': text += 3; break;
            case 'w': text += 4; break;
            case 'l': text++; break;
            }
        }
    }
    return maximum < lines ? lines : maximum;
}
