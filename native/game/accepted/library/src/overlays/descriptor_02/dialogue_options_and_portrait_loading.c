/*
 * Parse dialogue prefixes and position the window pointer.
 * func_000ead04 loads portrait pixels and their palette, with a blank
 * fallback when the lookup fails.
 */
#include "common/bcopy.h"
#include "game/combat_draw_commands.h"
#include "game/dialogue_text.h"
#include "game/ovl02_dialogue.h"

typedef struct {
    u8 fields30[4];
    u8 speed;
    u8 fields35[0x85];
    u8 flags;
    u8 fieldsBB[6];
    u8 control;
} DialogueOptions;

extern u8 D_800E7ABC;
extern u8 D_800E7ABD;
extern u8 D_8019E1A4[];
typedef struct { u8 pad[0x31]; volatile u8 flags; } ScenarioResourceFlags;
extern u8 g_scenario_resource_containers[];
extern void *D_8019E1AC;
extern u8 D_8018F480;

extern void *func_00045bec(u32 identity, u32 variant, void **palette);
extern void *resource_alloc(u32 size);

#define CONTROL D_800E7AC1
#define BELOW_LEFT(x) (!(CONTROL & 4) ? \
    (DIALOGUE->style < 2 ? \
        ((DIALOGUE->style == 0 && DIALOGUE->portraitSide == 0) ? \
            (DIALOGUE->portrait >= 0 ? (x) < 56 : (x) < 8) : (x) < 8) : (x) < 7) : ((x) < 0))
#define RIGHT_EDGE (!(CONTROL & 4) ? \
    (DIALOGUE->style < 2 ? \
        (DIALOGUE->style == 0 ? \
            (DIALOGUE->portraitSide ? DIALOGUE->columns * 7 - 1 : \
                DIALOGUE->columns * 7 + (DIALOGUE->portrait >= 0 ? 47 : -1)) : \
            DIALOGUE->columns * 7 - 1) : DIALOGUE->columns * 7 - 2) : DIALOGUE->columns * 7 - 9)
#define LEFT_EDGE (!(CONTROL & 4) ? \
    (DIALOGUE->style < 2 ? \
        (DIALOGUE->style == 0 ? (DIALOGUE->portraitSide ? 8 : (DIALOGUE->portrait >= 0 ? 56 : 8)) : 8) : 7) : 0)

void func_000ea350(void)
{
    u32 x = D_800E7ABD | (D_800E7ABC << 8);
    if (!DIALOGUE->pointerSide)
        DIALOGUE->pointerX = x - (DIALOGUE->targetX - (s16)DIALOGUE->width / 2 + 20);
    else
        DIALOGUE->pointerX = x - (DIALOGUE->targetX - (s16)DIALOGUE->width / 2 - 12);
    {
        s32 x = DIALOGUE->pointerX;
        if (BELOW_LEFT(x)) DIALOGUE->pointerX = LEFT_EDGE;
    }
    {
        s32 x = DIALOGUE->pointerX;
        if (RIGHT_EDGE < x) {
            DialogueState *state = DIALOGUE;
            state->pointerX = !(CONTROL & 4) ?
                (state->style < 2 ?
                    ((state->style == 0 && state->portraitSide == 0) ?
                        state->columns * 7 + (state->portrait >= 0 ? 47 : -1) :
                        state->columns * 7 - 1) : state->columns * 7 - 2) : state->columns * 7 - 9;
        }
    }
}

#undef CONTROL
#undef BELOW_LEFT
#undef RIGHT_EDGE
#undef LEFT_EDGE

void func_000ea628(void)
{
    DialogueState *state = DIALOGUE;
    if (state->field41 != 0) {
        state->expansion = D_8019E1A4[state->field3F++];
        state = DIALOGUE;
        if (state->expansion == -0x80) {
            state->field41 = 0;
            state->expansion = 0;
        }
    }
}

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

/* KMC narrows this expression to the width of each destination field. */
#define DECIMAL_VALUE(digits) \
    (((digits)[0] - '0') * 100 + ((digits)[1] - '0') * 10 + ((digits)[2] - '0'))

s32 func_000ea8ec(u8 *digits)
{
    return DECIMAL_VALUE(digits);
}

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
        case '-': {
            u8 *control = &((DialogueOptions *)&D_800E7A30)->control;
            *control |= 4;
            D_8019E194->cursor += 2;
            break;
        }
        case 'S':
            D_8019E194->field48 |= 1 << (D_8019E194->cursor[2] - '0');
            D_8019E194->cursor += 3;
            break;
        case 'b': {
            u8 *control = &((DialogueOptions *)&D_800E7A30)->control;
            *control |= 1;
            D_8019E194->cursor += 2;
            break;
        }
        case 'x': {
            u8 *flags = &((DialogueOptions *)&D_800E7A30)->flags;
            *flags |= 0x80;
            D_8019E194->cursor += 2;
            break;
        }
        case 'k':
            D_8019E194->field41 = 1;
            D_8019E194->cursor += 2;
            break;
        case 'g': {
            u8 *flags = &((DialogueOptions *)&D_800E7A30)->flags;
            *flags ^= 0x20;
            D_8019E194->cursor += 2;
            break;
        }
        case 'u': {
            u8 *flags = &((DialogueOptions *)&D_800E7A30)->flags;
            *flags |= 8;
            D_8019E194->cursor += 2;
            break;
        }
        case 'm': {
            u8 *flags = &((DialogueOptions *)&D_800E7A30)->flags;
            *flags |= 0x10;
            D_8019E194->cursor += 2;
            break;
        }
        case 'f':
            D_8019E194->portraitVariant = 0;
            D_8019E194->portrait = DECIMAL_VALUE(D_8019E194->cursor + 2);
            D_8019E194->cursor += 5;
            break;
        case 'F':
            D_8019E194->portraitVariant = 1;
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
            D_800E7A30.field02[2] = DECIMAL_VALUE(D_8019E194->cursor + 2);
            D_8019E194->cursor += 5;
            break;
        default:
            return;
        }
    }
}

#undef DECIMAL_VALUE

void func_000eacc0(void)
{
    u16 *p = &D_800E7A30.flags;
    *p |= 0x1000;
    DIALOGUE->field3C = 99;
    ((ScenarioResourceFlags *)g_scenario_resource_containers)->flags |= 2;
}

int func_000eacfc(int value)
{
    return value & 0xFFFF;
}

/* Missing portraits share a zeroed 40 by 48 buffer for both texture and palette. */
void func_000ead04(s32 identity, s32 variant)
{
    void *palette;
    void *texture;
    void *buffer;

    /* The renderer passes a signed halfword; lookup consumes byte selectors. */
    texture = func_00045bec((u8)identity, (u8)variant, &palette);
    if (texture == 0) {
        if (D_8019E1AC == 0) {
            buffer = resource_alloc(0x780);
            D_8019E1AC = buffer;
            bzero(buffer, 0x780);
        }
        texture = palette = D_8019E1AC;
    }

    COMBAT_DRAW_PAIR(0xFD500000, (u32)texture);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073BF19A);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5480A00, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x0009C0BC);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)palette);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    D_8018F480 = 2;
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
}

static const u32 s_padEE28[2] = { 0 };
