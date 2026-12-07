#include "game/ovl02_dialogue_inline.h"

extern s8 *strchr(const s8 *text, int code);
extern char *strncpy(char *dst, const char *src, u32 count);
extern int strlen(const s8 *text);
extern u16 func_0004f3c8(s8 *text);
extern u8 func_0004f2e4(u8 code, s32 alternate);

#define ADD_COMMAND_SPACING(width) { \
    s32 right; \
    if (!(D_800E7AC1 & 4)) { \
        DialogueState *state = DIALOGUE; \
        right = state->style < 2 ? \
            (state->style == 0 && !state->portraitSide ? \
                state->columns * 7 + (state->portrait >= 0 ? 55 : 7) : \
                state->columns * 7 + 7) : state->columns * 7 + 6; \
    } else right = DIALOGUE->columns * 7 - 1; \
    { \
        u32 used = width; \
        if (!(D_800E7AC1 & 4)) { \
            if (DIALOGUE->style < 2) { \
                if (DIALOGUE->style == 0) { \
                    if (DIALOGUE->portraitSide) { \
                        width = used + (right + 8U - DIALOGUE->columns * 7); \
                    } else { \
                        s32 line_width = DIALOGUE->columns * 7; \
                        width = used + ((DIALOGUE->portrait >= 0 ? right - 40 : right + 8) - line_width); \
                    } \
                } else { \
                    width = used + (right + 8U - DIALOGUE->columns * 7); \
                } \
            } else { \
                width = used + (right + 9 - DIALOGUE->columns * 7); \
            } \
        } else { \
            width = used + (right + 16 - DIALOGUE->columns * 7); \
        } \
    } \
}

u16 func_000e98bc(u8 *cursor, s32 minimum)
{
    char buffer[256];
    u16 maximum = 0, width, line;
    u8 code;

    if (!cursor) return 0;
    line = 0;
    do {
        u8 copy_count;
        width = 0;
        while ((code = *cursor++) != 0) {
            if (func_00051450(code)) {
                cursor++;
                width += 11;
            } else if (code == '{') {
                u8 *end = (u8 *)strchr((s8 *)cursor, '}');
                if (end) {
                    s32 bytes;
                    cursor--;
                    bytes = end - cursor + 1;
                    strncpy(buffer, (char *)cursor, bytes);
                    width += func_0004f3c8((s8 *)buffer);
                    cursor += bytes;
                }
            } else if (code == '@') {
                code = *cursor++;
                if (((code == 'n') | (code == 'c')) || code == '/') {
                    line++;
                    break;
                }
                switch (code) {
                case '<': case 'F': case 'T': case 'e': case 'f': case 't': cursor += 3; break;
                case 'w': cursor += 4; break;
                case '%':
                    width += func_0004f3c8((s8 *)D_8018F440[*cursor++]);
                    break;
                case '&': {
                    u8 *insert = D_8018F440[*cursor++];

                    copy_count = *cursor - '0';
                    strncpy(buffer, (char *)insert, copy_count);
                    cursor++;
                    width += func_0004f3c8((s8 *)buffer);
                    break;
                }
                case '!': {
                    u8 *insert = D_8018F440[*cursor++];
                    copy_count = abbreviated_length(insert);
                    strncpy(buffer, (char *)insert, copy_count);
                    width += func_0004f3c8((s8 *)buffer);
                    break;
                }
                case 'z': {
                    u8 *last = last_character(D_8018F440[*cursor++]);
                    if (last) width += func_0004f2e4(*last, 0);
                    cursor++;
                    break;
                }
                case 'l': cursor++; break;
                case ':':
                    if ((u32)strlen((s8 *)D_8018F440[*cursor++]) >= 6)
                        width += func_0004f3c8((s8 *)D_8019E190.insertion);
                    break;
                case 'i':
                    ADD_COMMAND_SPACING(width);
                    break;
                case 'p':
                    if (line == 2)
                        ADD_COMMAND_SPACING(width);
                    break;
                }
            } else {
                width += func_0004f2e4(code, 0);
            }
        }
        if (width > maximum) maximum = width;
        if ((code == 'c') | (code == '/')) line = 0;
    } while (code != 0);
    {
        s32 result = maximum;
        if (result < minimum) result = minimum;
        return result;
    }
}
