#include "game/dialogue_text.h"

typedef struct {
    u8 prefix[8];
    u8 *cursor;
    u8 fields0C[8];
    s16 portrait;
    u8 fields16[4];
    u16 columns, field1C, rows;
    u8 fields20[0x21];
    u8 field41, fields42[5], style, field48, field49, portrait_variant, field4B;
    u8 fields4C[2], field4E, field4F, field50, field51, field52;
} DialoguePrefix;

extern DialoguePrefix *D_8019E194;
typedef struct {
    u8 fields30[4];
    u8 speed;
    u8 fields35[0x85];
    u8 flags;
    u8 fieldsBB[6];
    u8 control;
} DialogueOptions;
extern DialogueOptions D_800E7A30;

/* KMC narrows this expression to the width of each destination field. */
#define DECIMAL_VALUE(digits) \
    (((digits)[0] - '0') * 100 + ((digits)[1] - '0') * 10 + ((digits)[2] - '0'))

void func_000ea930(void)
{
    while (*D_8019E194->cursor == '@') {
        switch (D_8019E194->cursor[1]) {
        case '*':
            D_8019E194->style = 1;
            D_8019E194->cursor += 2;
            break;
        case 'A':
            D_8019E194->field51 = 1;
            D_8019E194->cursor += 2;
            break;
        case '$':
            D_8019E194->style = 2;
            D_8019E194->cursor += 2;
            break;
        case '-':
            D_800E7A30.control |= 4;
            D_8019E194->cursor += 2;
            break;
        case 'S':
            D_8019E194->field48 |= 1 << (D_8019E194->cursor[2] - '0');
            D_8019E194->cursor += 3;
            break;
        case 'b':
            D_800E7A30.control |= 1;
            D_8019E194->cursor += 2;
            break;
        case 'x':
            D_800E7A30.flags |= 0x80;
            D_8019E194->cursor += 2;
            break;
        case 'k':
            D_8019E194->field41 = 1;
            D_8019E194->cursor += 2;
            break;
        case 'g':
            D_800E7A30.flags ^= 0x20;
            D_8019E194->cursor += 2;
            break;
        case 'u':
            D_800E7A30.flags |= 8;
            D_8019E194->cursor += 2;
            break;
        case 'm':
            D_800E7A30.flags |= 0x10;
            D_8019E194->cursor += 2;
            break;
        case 'f':
            D_8019E194->portrait_variant = 0;
            goto portrait;
        case 'F':
            D_8019E194->portrait_variant = 1;
        portrait:
            D_8019E194->portrait = DECIMAL_VALUE(D_8019E194->cursor + 2);
            D_8019E194->cursor += 5;
            break;
        case 'l':
            D_8019E194->field4B = D_8019E194->cursor[2] - '0';
            D_8019E194->cursor += 3;
            break;
        case 'v':
            D_8019E194->columns = DECIMAL_VALUE(D_8019E194->cursor + 2);
            D_8019E194->cursor += 5;
            break;
        case 'y':
            D_8019E194->rows = DECIMAL_VALUE(D_8019E194->cursor + 2);
            D_8019E194->cursor += 5;
            break;
        case 'r':
            D_8019E194->field4E = 1;
            D_8019E194->cursor += 2;
            break;
        case '^':
            D_8019E194->field52 = 1;
            D_8019E194->cursor += 2;
            break;
        case '<':
            D_800E7A30.speed = DECIMAL_VALUE(D_8019E194->cursor + 2);
            D_8019E194->cursor += 5;
            break;
        default:
            return;
        }
    }
}
