#include "game/ovl02_dialogue.h"

extern u16 D_800E9C0C;
extern s16 D_800E7A36, D_800E7A38;
extern u8 D_800E920C, D_800E7ABA, D_800E7A34;
extern u8 D_8019EE40[];
extern char D_8019E3F8[];
extern void func_000E5968(s16 window);
extern void func_000E93A4(s32 advance);
extern s32 func_000eacfc(s32 code), func_000ea8ec(u8 *digits);
#include "game/sound_loader_calls.h"
extern s32 ui_set_scroll_window(s32 callback, s16 x, s16 y, s16 arg3, u16 arg4);
extern void memset_00023780(void *dst, s32 size);
extern int sprintf(char *buffer, const char *format, ...);

extern struct {
    u8 high, low;
    u8 rest[166];
} D_800E8350[];

#define APPEND(value) (DIALOGUE->textBuffer[DIALOGUE->field34++] = (value))

u8 func_000E87F8(void)
{
    s32 value;
    DialogueState *state;
    DIALOGUE->ticks += D_800E9C0C;
    while (DIALOGUE->ticks > 256) {
        u8 code;
        if (DIALOGUE->insert) {
            code = *DIALOGUE->insert;
            if (!code) {
                DIALOGUE->insert = 0;
                goto read_text;
            }
            if (func_00051450(code)) {
                u8 *insert = DIALOGUE->insert;
                u16 glyph = func_000eacfc(insert[1] | (insert[0] << 8));
                func_000E93A4(1);
                APPEND(glyph >> 8);
                APPEND(glyph);
                DIALOGUE->insert += 2;
                if (!(DIALOGUE->field48 & 1))
                    func_0003ff4c(1, 4, 26, 10, 0);
            } else {
                func_000E93A4(1);
                APPEND(*DIALOGUE->insert++);
                if (!(DIALOGUE->field48 & 1))
                    func_0003ff4c(1, 4, 26, 10, 0);
            }
            if (++DIALOGUE->insertUsed >= DIALOGUE->insertLimit)
                DIALOGUE->insert = 0;
        } else {
        read_text:
            code = *DIALOGUE->cursor;
            if (!code) {
                u16 *flags = &D_800E7A30.flags;
                *flags |= 0x1000;
                DIALOGUE->field3C = 99;
                DIALOGUE->ticks = 256;
            } else if (func_00051450(code)) {
                func_000E93A4(1);
                APPEND(*DIALOGUE->cursor++);
                APPEND(*DIALOGUE->cursor++);
                if (!(DIALOGUE->field48 & 1))
                    func_0003ff4c(1, 4, 26, 10, 0);
            } else if (code == '{') {
                func_000E93A4(1);
                do {
                    APPEND(*DIALOGUE->cursor++);
                } while (*DIALOGUE->cursor != '}');
                APPEND(*DIALOGUE->cursor++);
            } else if (code != '@') {
                func_000E93A4(1);
                APPEND(*DIALOGUE->cursor++);
                if (!(DIALOGUE->field48 & 1))
                    func_0003ff4c(1, 4, 26, 10, 0);
            } else {
                u8 *start = DIALOGUE->cursor;
                u8 command;
                DIALOGUE->cursor += 2;
                command = start[1];
                switch (command) {
                case 'c': {
                    DialogueState *state;
                    DIALOGUE->field18 = 99;
                    func_000E93A4(0);
                    state = DIALOGUE;
                    state->field53 = state->firstLine = state->field55;
                    state->textOffset = state->field34;
                    DIALOGUE->field18 = 0;
                    DIALOGUE->field1C = 0;
                    DIALOGUE->ticks = 256;
                    break;
                }
                case '/': {
                    DialogueState *state;
                    DIALOGUE->field18 = 99;
                    func_000E93A4(0);
                    state = DIALOGUE;
                    state->field53 = state->firstLine = state->field55 = 0;
                    state->textOffset = state->field34 = 0;
                    DIALOGUE->field18 = 0;
                    DIALOGUE->field1C = 0;
                    memset_00023780(DIALOGUE->lineFlags, 96);
                    memset_00023780(DIALOGUE->lineOffsets, 192);
                    memset_00023780(DIALOGUE->textBuffer, 768);
                    DIALOGUE->ticks = 256;
                    break;
                }
                case 'n':
                    DIALOGUE->field18 = 99;
                    func_000E93A4(0);
                case '#':
                    DIALOGUE->ticks += 256;
                    break;
                case 'a':
                    DIALOGUE->field3C = 3;
                    DIALOGUE->ticks = 256;
                    break;
                case 'p':
                    DIALOGUE->field42 = 1;
                    DIALOGUE->field43 = 0;
                    DIALOGUE->field3C = 6;
                    DIALOGUE->ticks = 256;
                    break;
                case 'i':
                    if (DIALOGUE->columns < DIALOGUE->field18 + 1) DIALOGUE->field42 = 3;
                    else DIALOGUE->field42 = 2;
                    DIALOGUE->field43 = 0;
                    DIALOGUE->field3C = 6;
                    DIALOGUE->ticks = 256;
                    break;
                case 'e': {
                    s32 slot = ui_set_scroll_window((s32)func_000E5968, D_800E7A36, D_800E7A38, 0, 0);
                    value = func_000ea8ec(DIALOGUE->cursor);
                    D_800E8350[slot].high = value >> 8;
                    D_800E8350[slot].low = value;
                    DIALOGUE->cursor += 3;
                    break;
                }
                case 'f':
                    DIALOGUE->portraitVariant = 0;
                    DIALOGUE->field16 = func_000ea8ec(DIALOGUE->cursor);
                    DIALOGUE->cursor += 3;
                    if ((s16)DIALOGUE->field16 != DIALOGUE->portrait) DIALOGUE->field3C = 9;
                    DIALOGUE->ticks = 256;
                    break;
                case 'F':
                    DIALOGUE->portraitVariant = 1;
                    DIALOGUE->field16 = func_000ea8ec(DIALOGUE->cursor);
                    DIALOGUE->cursor += 3;
                    if ((s16)DIALOGUE->field16 != DIALOGUE->portrait) DIALOGUE->field3C = 9;
                    DIALOGUE->ticks = 256;
                    break;
                case 's': {
                    u8 *flags = &D_800E7ABA;
                    *flags |= 1;
                    DIALOGUE->field3C = 4;
                    DIALOGUE->ticks = 256;
                    break;
                }
                case 'k':
                    DIALOGUE->field3F = 0;
                    DIALOGUE->field41 = 1;
                    DIALOGUE->field3C = 5;
                    DIALOGUE->ticks = 256;
                    break;
                case 'm': {
                    u8 *flags = &D_800E7ABA;
                    *flags |= 16;
                    DIALOGUE->ticks += 256;
                    break;
                }
                case 'g': {
                    u8 *flags = &D_800E7ABA;
                    *flags ^= 32;
                    DIALOGUE->ticks += 256;
                    break;
                }
                case '1':
                    DIALOGUE->field3C = 7;
                    DIALOGUE->field44 = 1;
                    DIALOGUE->field45 = func_000ea7d8();
                    DIALOGUE->field46 = DIALOGUE->field1C - DIALOGUE->field45;
                    DIALOGUE->ticks = 256;
                    break;
                case '2': case '3': case '4': case '5': case '6': case '7': case '8': case '9':
                    func_000ea684('#');
                    DIALOGUE->ticks += 256;
                    break;
                case 'w': {
                    value = *DIALOGUE->cursor++ - '0';
                    D_8019EE40[value] = func_000ea8ec(DIALOGUE->cursor);
                    state = DIALOGUE;
                    goto consume_digits;
                }
                case 't': {
                    DialogueState *owner;
                    DIALOGUE->delay = func_000ea8ec(DIALOGUE->cursor);
                    if (!DIALOGUE->delay) DIALOGUE->delay = 1;
                    else DIALOGUE->delay = (DIALOGUE->delay << 9) / D_800E9C0C;
                    owner = DIALOGUE;
                    owner->field3C = 8;
                    owner->cursor += 3;
                    DIALOGUE->ticks = 256;
                    break;
                }
                case 'T': {
                    DialogueState *owner;
                    DIALOGUE->delay = func_000ea8ec(DIALOGUE->cursor);
                    if (!DIALOGUE->delay) DIALOGUE->delay = 1;
                    owner = DIALOGUE;
                    owner->field3C = 11;
                    owner->cursor += 3;
                    DIALOGUE->ticks = 256;
                    break;
                }
                case '%':
                    DIALOGUE->insert = D_8018F440[*DIALOGUE->cursor++];
                    DIALOGUE->insertLimit = 99;
                    DIALOGUE->insertUsed = 0;
                    DIALOGUE->ticks += 256;
                    break;
                case '&':
                    DIALOGUE->insert = D_8018F440[*DIALOGUE->cursor++];
                    DIALOGUE->insertLimit = *DIALOGUE->cursor++ - '0';
                    if (!DIALOGUE->insertLimit) DIALOGUE->insert = 0;
                    DIALOGUE->insertUsed = 0;
                    DIALOGUE->ticks += 256;
                    break;
                case '!':
                    DIALOGUE->insert = D_8018F440[*DIALOGUE->cursor++];
                    DIALOGUE->insertLimit = func_000e94c4(DIALOGUE->insert);
                    if (!DIALOGUE->insertLimit) DIALOGUE->insert = 0;
                    DIALOGUE->insertUsed = 0;
                    DIALOGUE->ticks += 256;
                    break;
                case 'z':
                    DIALOGUE->insert = func_000e9440(D_8018F440[*DIALOGUE->cursor++]);
                    DIALOGUE->insertLimit = 99;
                    DIALOGUE->insertUsed = 0;
                    DIALOGUE->ticks += 256;
                    break;
                case ':':
                    if (func_000e9eb0(D_8018F440[*DIALOGUE->cursor++]) >= 6) {
                        DIALOGUE->insert = D_8019E190.insertion;
                        DIALOGUE->insertLimit = 99;
                        DIALOGUE->insertUsed = 0;
                    }
                    DIALOGUE->ticks += 256;
                    break;
                case '-': {
                    u8 *flags = &D_800E7AC1;
                    *flags |= 4;
                    DIALOGUE->ticks += 256;
                    break;
                }
                case 'l':
                    APPEND('{'); APPEND('C'); APPEND(*DIALOGUE->cursor++); APPEND('}');
                    DIALOGUE->ticks += 256;
                    break;
                case '=': {
                    s32 offset = (DIALOGUE->columns - func_000e9eb0(DIALOGUE->cursor)) * 7 / 2;
                    sprintf((char *)DIALOGUE->textBuffer + DIALOGUE->field34, D_8019E3F8, offset < 0 ? 0 : offset);
                    state = DIALOGUE;
                    state->field34 += 6;
                    state->ticks += 256;
                    break;
                }
                case 'R': DIALOGUE->field4E = 0; DIALOGUE->ticks += 256; break;
                case 'r': DIALOGUE->field4E = 1; DIALOGUE->ticks += 256; break;
                case '<': {
                    s32 count = func_000ea8ec(DIALOGUE->cursor);
                    state = DIALOGUE;
                    D_800E7A34 = count;
                }
                consume_digits:
                    state->cursor += 3;
                    state->ticks += 256;
                    break;
                }
            }
        }
        DIALOGUE->ticks -= 256;
    }
    DIALOGUE->textBuffer[DIALOGUE->field34] = 0;
    return D_800E920C;
}
