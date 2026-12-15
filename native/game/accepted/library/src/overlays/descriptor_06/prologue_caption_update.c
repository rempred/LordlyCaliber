/*
 * Advance the prologue caption a few bytes at a time.
 * Interpret the script's line, wait, clear and end commands and
 * center each new line using func_000fbbe4.
 */
#include "game/ovl06_card_text.h"
extern const char D_801B4A54[];
s32 func_000fbbe4(u8 *text);
s32 func_00051450(u8 byte);
int sprintf(char *buffer, const char *format, ...);

#define COPY_BYTE() (D_801B3390->text[D_801B3390->length++] = *D_801B3390->script++)
#define POSITION_TEXT(y) {                                                      \
    sprintf((char *)D_801B3390->text + D_801B3390->length, D_801B4A54,          \
            (320 - func_000fbbe4(D_801B3390->script)) >> 1, (y));               \
    D_801B3390->length += 10;                                                  \
    D_801B3390->text[D_801B3390->length] = 0;                                  \
}

void func_000fb854(void)
{
    if (D_801B3390->state != 1)
        return;
    if (D_801B3390->delay) {
        D_801B3390->delay--;
        return;
    }
    while (D_801B3390->state == 1 && D_801B3390->delay == 0) {
        if (*D_801B3390->script == '@') {
            u8 *command = D_801B3390->script;
            D_801B3390->script += 2;
            switch (command[1]) {
            case '0': D_801B3390->line = 0; POSITION_TEXT(195); break;
            case '1': D_801B3390->line = 1; break;
            case 'w': D_801B3390->delay = 40; break;
            case 'l': D_801B3390->delay = 90; break;
            case '2': D_801B3390->line = 2; POSITION_TEXT(210); break;
            case '3': D_801B3390->line = 3; break;
            case 'e': D_801B3390->state = 2; break;
            case 'c': D_801B3390->length = 0; break;
            }
        } else {
            if (func_00051450(*D_801B3390->script)) {
                COPY_BYTE();
                COPY_BYTE();
            } else {
                COPY_BYTE();
                if (!func_00051450(*D_801B3390->script) && *D_801B3390->script != '@')
                    COPY_BYTE();
            }
            D_801B3390->text[D_801B3390->length] = 0;
            D_801B3390->delay = 1;
            return;
        }
    }
}



