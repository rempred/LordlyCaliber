/*
 * Open, update and draw speech windows with portraits and scrolling text.
 * func_000E5968 installs the window callbacks. func_000E87F8 advances
 * the text cursor and fills the line buffer.
 */
#include "common/syncprintf.h"
#include "common/types.h"
#include "game/boot_command_stream.h"
#include "game/combat_draw_commands.h"
#include "game/dialogue_text.h"
#include "game/ovl02_dialogue.h"
#include "game/ovl02_dialogue_calls.h"
#include "game/ovl02_dialogue_inline.h"
#include "game/sound_loader_calls.h"
#include "game/texture_load_calls.h"

typedef struct {
    void (*callback0)(void), (*callback1)(void);
    void (*callback2)(s32);
    u16 stateBytes, unknown0E;
    u32 field10;
} DialogueCallbacks;

typedef struct {
    u16 flags;
    u8 field02, field03, speed, unknown05;
    s16 left, top, right, bottom;
    u16 field0E, field10, field12;
} DialogueHeader;

typedef union {
    s32 packed;
    struct { s16 x, y; } axis;
} DialoguePosition;

typedef struct {
    u8 prefix[0x24];
    DialoguePosition position, target;
    u8 fields2C[0xC];
    u16 step;
    u8 fields3A[4];
    u8 arrived;
} DialogueMovement;

typedef struct {
    DialogueHeader header;
    DialogueCallbacks callbacks;
} DialogueWindow;

u8 D_8019EE34;

extern struct {
    u16 width, height;
    u8 unknown04[0x5C];
    u8 command, textIndex, flags, preset;
    u8 startXHi, startXLo, targetXHi, unknown67, targetXLo, control;
    u8 portraitHi, portraitLo, startYHi, startYLo, archiveHi, archiveLo;
} D_800E7A58;
extern u8 D_800E91D0[];
static u8 s_insertionE1C8[8];

static u8 *D_8019E190 = s_insertionE1C8;

DialogueState *D_8019E194 = (DialogueState *)D_800E91D0;

static u8 D_8019E198[12] = "{C0}{V3}";

u8 D_8019E1A4[8] = { 0x00, 0x05, 0x03, 0x01, 0xFD, 0xFA, 0x80, 0x00 };

void *D_8019E1AC = 0;

s32 D_8019E1B0[6] = { 0, 1, 2, 3, 4, 0 };

static u8 s_insertionE1C8[8] = "{T05}";

static char s_fieldSizeError[40] = "speech.c: FieldWk size overflow (%d)\n";

static char D_8019E1F8[20] = "Kao No Error %d\n";

static char D_8019E20C[32] = "Serifu position X error: x=%d\n";

static char D_8019E22C[60] = "speech.c: String buffer size overflow (StrBufIdx=%d)\n";
extern u8 D_800E7A32;
extern u8 D_800E7A33;
extern s16 D_800E7A38;
extern s16 D_800E7A3A;
extern s16 D_800E7A3C;
extern u8 D_800E7ABA;
extern u8 D_800E920C;
extern u16 *D_800C4BDC;
extern u16 *D_800C4C4C;
extern u16 *D_800E8108;
extern const CombatDrawCommand D_801869C8[];
extern struct { s16 left, top, right, bottom; } D_800E7A36;
extern u16 D_800E9C0C;
extern u8 D_800E7A34;
extern u8 D_8019EE40[];
extern u8 D_8019EE48;
extern u8 D_800E8359[];
extern char D_8019E3F8[];
extern struct {
    u8 high, low;
    u8 rest[166];
} D_800E8350[];
extern u8 *D_8019EE30;

extern void bzero(void *, int);
extern void func_000ea930(void);
void func_00008A74(s16 a, s16 b, s16 c, s16 d);
extern void func_000ea628(void);
extern void func_000eacc0(void);
extern void func_0004c7d4(s32,s32,s32,s32,s32,s32);
extern void func_000e48f0(void);
extern void func_0004cb6c(s32,s32,s32,s32,s32,s32,s32);
extern void func_0004c848(s32,s32,s32,s32,s32,s32,s32,s32,s32);
extern void func_000ead04(s32,s32);
extern void func_0004f1e8(void);
extern void func_0004ef34(void *text, s32 x, s32 y);
extern void func_000e4930(void);
extern s32 func_000eacfc(s32 code);
extern s32 func_000ea8ec(u8 *digits);
extern s32 ui_set_scroll_window(s32 callback, s16 x, s16 y, s16, u16);
extern int sprintf(char *buffer, const char *format, ...);
extern s8 *strchr(const s8 *text, int code);
extern char *strncpy(char *dst, const char *src, u32 count);
extern int strlen(const s8 *text);
extern u16 func_0004f3c8(s8 *text);
extern u8 func_0004f2e4(u8 code, s32 alternate);

void func_000E659C(void);
void func_000E65DC(void);
void func_000E6620(int slot);
static void func_000E6B14(void);
void func_000E6D90(void);
static void func_000E93A4(s32 k);
static void func_000ea184(void);

void func_000E5960(void)
{
}

#define FLAGS D_800E7A58.flags
#define CONTROL D_800E7A58.control
/* These repeated expressions follow the retail branch trees; they deliberately
 * reload the shared object when used again after stores. */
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

void func_000E5968(s16 windowId)
{
    u8 *archive = 0;
    s32 preset;
    s32 value;
    s32 left;
    s16 nearLeft, nearRight, outsideLeft;
    u16 width, currentX;
    DialogueState *geometry;

    DialogueCallbacks *callbacks = &((DialogueWindow *)&D_800E7A30)->callbacks;

    D_800E7A32 |= 9;
    D_800E7A33 |= 1;
    D_800E7A30.flags |= 0x200;
    callbacks->callback0 = func_000E659C;
    callbacks->callback1 = func_000E65DC;
    callbacks->callback2 = func_000E6620;
    callbacks->stateBytes = 0x478;
    callbacks->field10 = 0;
    D_800E7A30.field02[2] = 8;
    /* KMC 2.7.2 needs this block boundary to retain the callback/header
     * address base and the archive's initial lifetime. The byte cannot have
     * bit 8 set: the clear executes exactly once. Its taken exit survives CSE,
     * then combine removes the test and unreachable store. Keep the nonempty
     * tail; an empty tail or do/while (0) loses that compiler context. */
    for (;;) {
        bzero(D_800E91D0, 0x478);
        if (!(D_800E7A32 & 0x100))
            break;
        D_800E7A32 = 0;
    }
    DIALOGUE->field00 = windowId;
    switch (D_800E7A58.command & 0xC0) {
    case 0:
        archive = boot_command_stream_dispatch(0x01A3B7B2,
            (D_800E7A58.archiveHi << 8) | D_800E7A58.archiveLo, -4, 0);
        break;
    case 0x40:
        break;
    case 0x80:
        archive = boot_command_stream_dispatch(0x021B8BA4,
            (D_800E7A58.archiveHi << 8) | D_800E7A58.archiveLo, -4, 0);
        break;
    }
    {
        DialogueState *state = DIALOGUE;
        u8 *text = archive + ((u32 *)archive)[
            ((D_800E7A58.command & 0x3F) << 8) | D_800E7A58.textIndex];
        state->portrait = -1;
        state->portraitAlpha = 255;
        state->cursor = state->text = text;
    }
    func_000ea930();
    if (DIALOGUE->style == 1) {
        DIALOGUE->columns = 36;
        DIALOGUE->rows = 3;
    } else {
        if (DIALOGUE->columns == 0)
            DIALOGUE->columns = (u32)func_000e98bc(DIALOGUE->text, 0) / 7U + 1;
        if (DIALOGUE->style == 0)
            DIALOGUE->rows = 3;
        else if (DIALOGUE->rows == 0)
            DIALOGUE->rows = func_000e9528(DIALOGUE->text);
    }
    if (DIALOGUE->columns >= 37) DIALOGUE->columns = 36;
    if ((D_800E7A58.portraitHi | D_800E7A58.portraitLo) != 0) {
        DIALOGUE->portrait = (D_800E7A58.portraitHi << 8) | D_800E7A58.portraitLo;
        if (DIALOGUE->portrait < 0) {
            DIALOGUE->portrait = -DIALOGUE->portrait;
            DIALOGUE->portraitVariant = 1;
        } else {
            DIALOGUE->portraitVariant = 0;
        }
    }
    FLAGS &= ~0x10;
    D_800E7A58.width = DIALOGUE->width = !(CONTROL & 4) ?
        (DIALOGUE->style < 2 ? (DIALOGUE->style == 0 ?
            DIALOGUE->columns * 7 + (DIALOGUE->portrait >= 0 ? 67 : 19) :
            DIALOGUE->columns * 7 + 19) : DIALOGUE->columns * 7 + 14) : DIALOGUE->columns * 7;
    D_800E7A58.height = DIALOGUE->height = !(CONTROL & 4) ?
        (DIALOGUE->style < 2 ? 61 : ({
            s32 gaps = DIALOGUE->rows - 1;
            s32 pixels;
            /* Retain the shared spacing factor for KMC's late folding. */
            gaps *= DIALOGUE->style < 2 ? 3 : 2;
            pixels = DIALOGUE->rows * 14 + 14;
            gaps + pixels;
        })) :
        (DIALOGUE->rows * 14 + (DIALOGUE->rows - 1) * (DIALOGUE->style < 2 ? 3 : 2));
    if (FLAGS & 4) DIALOGUE->portraitSide = 1;
    if (DIALOGUE->portrait >= 999) {
        func_00023940(D_8019E1F8, DIALOGUE->portrait);
        DIALOGUE->portrait = -1;
    }
    if (!(CONTROL & 8)) {
        if (!(FLAGS & 0x40)) {
            preset = D_800E7A58.preset >> 4;
            DIALOGUE->targetY = preset * 14 + ((s16)DIALOGUE->height / 2 + 19);
            preset = D_800E7A58.preset & 15;
            if (preset >= 8) func_00023940(D_8019E20C, preset);
            if (preset < 4)
                DIALOGUE->targetX = preset * 22 + ((s16)DIALOGUE->width / 2 + 28);
            else
                DIALOGUE->targetX = ((preset - 4) * 22 - (DIALOGUE->width - 211)) + ((s16)DIALOGUE->width / 2 + 16);
        } else {
            DIALOGUE->targetX = (s16)DIALOGUE->width / 2 + (D_800E7A58.startXLo | (D_800E7A58.startXHi << 8));
            DIALOGUE->targetY = (s16)DIALOGUE->height / 2 + (D_800E7A58.startYLo | (D_800E7A58.startYHi << 8));
        }
    } else {
        DIALOGUE->targetX = D_800E7A58.targetXLo | (D_800E7A58.targetXHi << 8);
        DIALOGUE->targetY = D_800E7A58.preset;
    }
    if (FLAGS & 0x80) DIALOGUE->targetX = 160;
    DIALOGUE->start.xy.x = D_800E7A58.startXLo | (D_800E7A58.startXHi << 8);
    DIALOGUE->start.xy.y = D_800E7A58.startYLo | (D_800E7A58.startYHi << 8);
    if (DIALOGUE->start.packed == 0 || DIALOGUE->style != 0) {
        DIALOGUE->start.xy.x = DIALOGUE->targetX;
        DIALOGUE->start.xy.y = DIALOGUE->targetY;
    }
    DIALOGUE->currentX = DIALOGUE->start.xy.x;
    DIALOGUE->currentY = DIALOGUE->start.xy.y;
    DIALOGUE->steps = ({
        s32 speed = D_800E7A30.field02[2] - 2;
        speed > 0 ? speed : 1;
    });
    if (((s16)DIALOGUE->targetX - (s16)DIALOGUE->currentX > 0 ?
         (s16)DIALOGUE->targetX - (s16)DIALOGUE->currentX : (s16)DIALOGUE->currentX - (s16)DIALOGUE->targetX) >=
        ((s16)DIALOGUE->targetY - (s16)DIALOGUE->currentY > 0 ?
         (s16)DIALOGUE->targetY - (s16)DIALOGUE->currentY : (s16)DIALOGUE->currentY - (s16)DIALOGUE->targetY)) {
        value = (s16)DIALOGUE->targetX - (s16)DIALOGUE->currentX;
        DIALOGUE->steps = (value > 0 ? value : (s16)DIALOGUE->currentX - (s16)DIALOGUE->targetX) / DIALOGUE->steps;
    } else {
        value = (s16)DIALOGUE->targetY - (s16)DIALOGUE->currentY;
        DIALOGUE->steps = (value > 0 ? value : (s16)DIALOGUE->currentY - (s16)DIALOGUE->targetY) / DIALOGUE->steps;
    }
    if (DIALOGUE->steps == 0) DIALOGUE->steps = 1;
    geometry = DIALOGUE;
    width = geometry->width;
    {
        s32 halfWidth = (s16)width / 2;
        left = geometry->targetX - halfWidth;
    }
    currentX = geometry->currentX;
    {
        s32 innerLeft = left + 20;
        nearLeft = currentX - innerLeft;
    }
    {
        s32 innerRight = width + left - 20;
        nearRight = innerRight - currentX;
    }
    {
        s32 outerLeft = left - 12;
        outsideLeft = currentX - outerLeft;
    }
    {
        s16 initialX = nearLeft;
        if (DIALOGUE->portraitSide == 0) {
            DialogueState *state = DIALOGUE;
            s32 x;
            state->pointerSide = 0;
            state->pointerX = initialX;
            x = DIALOGUE->pointerX;
            if (BELOW_LEFT(x) && nearLeft <= nearRight) {
                state = DIALOGUE;
                state->pointerX = outsideLeft;
                state->pointerSide = 1;
            }
        } else {
            DialogueState *state = DIALOGUE;
            s32 x;
            state->pointerSide = 1;
            state->pointerX = outsideLeft;
            x = DIALOGUE->pointerX;
            if (RIGHT_EDGE < x && nearLeft >= nearRight) {
                DialogueState *corrected = DIALOGUE;
                corrected->pointerX = initialX;
                corrected->pointerSide = 0;
            }
        }
    }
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
    if (!(FLAGS & 8)) {
        DialogueState *state = DIALOGUE;
        state->pointerEdge = 0;
        state->pointerY = state->height - 6;
    } else {
        DIALOGUE->pointerY = -11;
        DIALOGUE->pointerEdge = 1;
    }
}

#undef FLAGS
#undef CONTROL
#undef BELOW_LEFT
#undef RIGHT_EDGE
#undef LEFT_EDGE

void func_000E659C(void) {
    DIALOGUE->expansion = 0;
    func_000E6B14();
    if (DIALOGUE->field4F == 0) {
        func_000E6650();
    }
}

void func_000E65DC(void) {
    func_00008A74(D_800E7A36.left, D_800E7A38, D_800E7A3A, D_800E7A3C);
    func_000E6D90();
}

void func_000E6620(int slot) {
    D_8019EE48 = D_800E8359[slot * sizeof(*D_800E8350)] & 3;
}

void func_000E6650(void)
{
    switch (DIALOGUE->field3C) {
    case 0:
        DIALOGUE->field3C++;
        break;
    case 1:
        func_000ea184();
        if (!(D_800E7A30.flags & 0x800)) {
            if (DIALOGUE->field41) func_000ea628();
            if (DIALOGUE->field3E && !DIALOGUE->field41) DIALOGUE->field3C = 2;
        }
        break;
    case 2:
        do {
            u8 previous = D_800E920C;
            if (func_000E87F8() != previous) break;
        } while (!DIALOGUE->field51 && (*D_800C4BDC & 0x8000));
        break;
    case 3:
        if (*D_800C4BDC & 0x8000) DIALOGUE->field3C = 2;
        else if ((D_800E7AC1 & 1) && (*D_800C4BDC & 0x4000)) func_000eacc0();
        break;
    case 4: {
        u8 *flags = &D_800E7ABA;
        if (*flags & 2) {
            *flags &= ~3;
            DIALOGUE->field3C = 2;
        }
        break;
    }
    case 5:
        func_000ea628();
        if (!DIALOGUE->field41) DIALOGUE->field3C = 2;
        break;
    case 6:
        DIALOGUE->field43 += 16;
        if (*D_800C4BDC & 0x8000) {
            DIALOGUE->field3C = 2;
            DIALOGUE->field42 = 0;
        } else if ((D_800E7AC1 & 1) && (*D_800C4BDC & 0x4000)) func_000eacc0();
        break;
    case 7:
        if (*D_800C4C4C & 0x800) {
            if (DIALOGUE->field44 >= 2) {
                DIALOGUE->field44--;
                func_0003ff4c(1, 4, 6, 30, 0);
            }
        } else if (*D_800C4C4C & 0x400) {
            if (DIALOGUE->field44 < DIALOGUE->field45) {
                DIALOGUE->field44++;
                func_0003ff4c(1, 4, 6, 30, 0);
            }
        } else if (*D_800C4BDC & 0x8000) {
            if (DIALOGUE->field44 >= 2) func_000ea684(DIALOGUE->field44 + '0');
            DIALOGUE->lineFlags[DIALOGUE->field53 + DIALOGUE->field44 + DIALOGUE->field46] = 1;
            DIALOGUE->field44 = 0;
            DIALOGUE->field3C = 2;
            func_0003ff4c(1, 4, 0, 50, 0);
        } else if ((D_800E7AC1 & 1) && (*D_800C4BDC & 0x4000)) func_000eacc0();
        break;
    case 8:
        if (!--DIALOGUE->delay || (!DIALOGUE->field51 && (*D_800C4BDC & 0x8000)))
            DIALOGUE->field3C = 2;
        break;
    case 9:
        if (DIALOGUE->portraitAlpha - 50 < 0) {
            DIALOGUE->portraitAlpha = 0;
            DIALOGUE->field3C++;
            DIALOGUE->portrait = DIALOGUE->field16;
        } else DIALOGUE->portraitAlpha -= 50;
        break;
    case 10:
        if (DIALOGUE->portraitAlpha + 50 >= 255) {
            DIALOGUE->portraitAlpha = 255;
            DIALOGUE->field3C = 2;
        } else DIALOGUE->portraitAlpha += 50;
        break;
    case 11:
        if ((*D_800C4BDC & 0x8000) || !--DIALOGUE->delay) DIALOGUE->field3C = 2;
        break;
    case 99: {
        DialogueState *state = DIALOGUE;
        state->field3E = 0;
        state->targetX = state->currentX;
        state->targetY = state->currentY;
        DIALOGUE->field3C++;
        break;
    }
    default:
        if (!DIALOGUE->field3E) func_000ea184();
        break;
    }
    if (D_800E7ABA & 16) func_000ea350();
    func_000ea28c();
    if (DIALOGUE->field34 > 0x300) {
        func_00023940(D_8019E22C, DIALOGUE->field34);
        for (;;) {}
    }
}

static void func_000E6B14(void) {
    u8 mode;
    DIALOGUE->field50 = 0;
    if (DIALOGUE->field4F != 0) {
        DIALOGUE->textBuffer[DIALOGUE->lineOffsets[DIALOGUE->firstLine + DIALOGUE->rows] - 1] = 10;
    }
    mode = DIALOGUE->field3C;
    if ((mode == 3) | (mode == 6)) {
        goto held;
    }
    if (DIALOGUE->field52 == 0) {
        goto idle;
    }
    if (mode != 7) {
        goto idle;
    }
held:
    if ((*D_800E8108 & 0x10) && DIALOGUE->field53 != 0 && DIALOGUE->field4E == 0) {
        DIALOGUE->field4F = 0x80;
        if (*D_800C4C4C & 0x800) {
            if (DIALOGUE->firstLine != 0) {
                DIALOGUE->firstLine--;
                func_0003ff4c(1, 4, 2, 0x14, 0);
            }
        } else if (*D_800C4C4C & 0x400) {
            if (DIALOGUE->firstLine < DIALOGUE->field53) {
                DIALOGUE->firstLine++;
                func_0003ff4c(1, 4, 2, 0x14, 0);
            }
        }
        if (DIALOGUE->field44 != 0) {
            DIALOGUE->lineFlags[DIALOGUE->field53 + DIALOGUE->field44 + DIALOGUE->field46] = 1;
        }
        if (DIALOGUE->firstLine != 0) {
            DIALOGUE->field50 |= 1;
        }
        if (DIALOGUE->firstLine < DIALOGUE->field53) {
            DIALOGUE->field50 |= 2;
        }
    } else {
    idle:
        if (DIALOGUE->firstLine < DIALOGUE->field53) {
            if (!((DIALOGUE->field4F ^= 1) & 1)) {
                DIALOGUE->firstLine++;
                func_0003ff4c(1, 4, 2, 0x14, 0);
            }
        } else {
            DIALOGUE->field4F = 0;
            if (DIALOGUE->field44 != 0) {
                DIALOGUE->lineFlags[DIALOGUE->field53 + DIALOGUE->field44 + DIALOGUE->field46] = 0;
            }
        }
    }
    if (DIALOGUE->field4F != 0) {
        DIALOGUE->textBuffer[DIALOGUE->lineOffsets[DIALOGUE->firstLine + DIALOGUE->rows] - 1] = 0;
    }
}

#define CONTROL D_800E7AC1
#define FLAGS D_800E7ABA
#define EMIT COMBAT_DRAW_PAIR
/* Coordinate expressions retain separate reads of the shared dialogue object. */
#define TEXT_X(x) (!(CONTROL & 4) ? \
    (DIALOGUE->style < 2 ? \
        ((DIALOGUE->style == 0 && DIALOGUE->portraitSide == 0) ? \
            (x)+(DIALOGUE->portrait >= 0 ? 56 : 8) : (x)+8) : (x)+7) : (x))
#define UNTEXT_X(x) (!(CONTROL & 4) ? \
    (DIALOGUE->style < 2 ? \
        ((DIALOGUE->style == 0 && DIALOGUE->portraitSide == 0) ? \
            (x)-(DIALOGUE->portrait >= 0 ? 56 : 8) : (x)-8) : (x)-7) : (x))
/* Parenthesising the columns term retains KMC's x+offset evaluation order. */
#define RIGHT_X(x) (!(CONTROL & 4) ? \
    (DIALOGUE->style < 2 ? \
        (DIALOGUE->style == 0 ? (DIALOGUE->portraitSide ? (x)+(7+DIALOGUE->columns*7) : \
            (x)+((DIALOGUE->portrait >= 0 ? 55 : 7)+DIALOGUE->columns*7)) : (x)+(7+DIALOGUE->columns*7)) : \
        (x)+(6+DIALOGUE->columns*7)) : (x)+(-1+DIALOGUE->columns*7))
#define UNRIGHT_X(x) (!(CONTROL & 4) ? \
    (DIALOGUE->style < 2 ? \
        (DIALOGUE->style == 0 ? (DIALOGUE->portraitSide ? (x)+(8-DIALOGUE->columns*7) : \
            (x)+((DIALOGUE->portrait >= 0 ? -40 : 8)-DIALOGUE->columns*7)) : (x)+(8-DIALOGUE->columns*7)) : \
        (x)+(9-DIALOGUE->columns*7)) : (x)+(16-DIALOGUE->columns*7))

static inline s32 row_spacing(s32 n) { return DIALOGUE->style < 2 ? n*17 : n*16; }

#define LINE_Y(n) (!(CONTROL & 4) ? (DIALOGUE->style < 2 ? (n)*17+5 : (n)*16+7) : \
    ((n) * (DIALOGUE->style < 2 ? 17 : 16)))
#define MARKER_Y(n) (!(CONTROL & 4) ? (DIALOGUE->style < 2 ? (n)*17+7 : (n)*16+9) : \
    (row_spacing(n)+2))
#define MARKER_BOTTOM(n) (!(CONTROL & 4) ? (DIALOGUE->style < 2 ? (n)*17+18 : (n)*16+20) : \
    (row_spacing(n)+13))

static inline s32 bare_marker_source_y(s32 y, s32 n) { return DIALOGUE->style < 2 ? y + (-2-n*17) : y + (-2-n*16); }

#define UNMARKER_Y(y,n) (!(CONTROL & 4) ? (DIALOGUE->style < 2 ? (y)+(-7-(n)*17) : (y)+(-9-(n)*16)) : \
    bare_marker_source_y((y),(n)))
#define MARKER_SOURCE_X ({ s32 coordinate_x = TEXT_X(15); UNTEXT_X(coordinate_x); })
#define MARKER_SOURCE_Y(n) ({ s32 coordinate_y = MARKER_BOTTOM(n); UNMARKER_Y(coordinate_y,n); })
#define BOTTOM_Y(y) ((y) + (!(CONTROL & 4) ? 53 : (DIALOGUE->style < 2 ? 48 : 46)))
#define UNBOTTOM_Y(y) ((y) - (!(CONTROL & 4) ? 38 : (DIALOGUE->style < 2 ? 33 : 31)))
#define PORTRAIT_LEFT (DIALOGUE->portraitSide ? DIALOGUE->columns*7+16 : 8)
#define PORTRAIT_RIGHT (DIALOGUE->portraitSide ? DIALOGUE->columns*7+55 : 47)
#define PORTRAIT_LOCAL(x) (DIALOGUE->portraitSide ? (x)+(-16-DIALOGUE->columns*7) : (x)-8)

/* Draw the current dialogue record through every retail rendering phase.
 * Coordinate expressions preserve the compiler's staged arithmetic and
 * separate reads of shared state; field meanings remain conservative. */
void func_000E6D90(void)
{
    s32 portraitAlpha;
    s32 line;

    func_0004c7d4((s16)DIALOGUE->width, (s16)DIALOGUE->height,
        D_800E7A36.left, D_800E7A36.top, D_800E7A36.right, D_800E7A36.bottom);
    func_000e48f0();
    if (!(CONTROL & 4)) {
        if (DIALOGUE->style < 2) {
            if (DIALOGUE->alpha == 255) func_000e495c(8);
            else {
                func_000e495c(2);
                EMIT(0xFA000000, DIALOGUE->alpha | 0xFFFFFF00);
                EMIT(0xFCFF97FF, 0xFF2CFE7F);
            }
            func_000E4C54(0x02093576, 0, 1);
            func_0004cb6c(8, 0, (s16)DIALOGUE->width - 12, 60, 0, 0, 0);
            func_000E4BE0(0x02093576, 0, 0);
            func_0004cb6c(0, 0, 7, 60, 0, 0, 0);
            func_000E4BE0(0x02093576, 0, 2);
            func_0004cb6c((s16)DIALOGUE->width - 11, 0, (s16)DIALOGUE->width - 1, 60, 0, 0, 0);
            if (DIALOGUE->alpha != 255) func_000e48f0();
            if (DIALOGUE->field50 & 1) {
                func_000e495c(8);
                func_000E4BE0(0x02093576, 0, 6);
                func_0004cb6c((s16)DIALOGUE->width - 11, 4, (s16)DIALOGUE->width - 4, 11, 0, 0, 0);
            }
            if (DIALOGUE->field50 & 2) {
                func_000e495c(8);
                func_000E4BE0(0x02093576, 0, 6);
                func_0004cb6c((s16)DIALOGUE->width - 11, (s16)DIALOGUE->height - 15,
                    (s16)DIALOGUE->width - 4, (s16)DIALOGUE->height - 8, 8, 0, 0);
            }
        }
    } else {
        EMIT(0xDE000000, (u32)D_801869C8);
        EMIT(0xD9000000, 0);
        EMIT(0xFCFFFFFF, 0xFFFDF6FB);
        EMIT(0xE200001C, 0x00504240);
        EMIT(0xFA000000, 0);
        EMIT(0xE7000000, 0);
        EMIT(((((D_800E7A36.right*4)&0xFFF)<<12) | 0xE4000000) | ((D_800E7A36.bottom*4)&0xFFF),
            (((D_800E7A36.left*4)&0xFFF)<<12) | ((D_800E7A36.top*4)&0xFFF));
        EMIT(0xE1000000, 0);
        EMIT(0xF1000000, 0);
        EMIT(0xE7000000, 0);
        func_000e48f0();
    }
    if (DIALOGUE->portrait >= 0) {
        s32 left, right, coordinate, sourceX;
        portraitAlpha = ((DIALOGUE->alpha + 1) * DIALOGUE->portraitAlpha) >> 8;
        if ((u32)portraitAlpha < 255) {
            func_000e495c(2);
            EMIT(0xFCFFFFFF, 0xFFFCF67B);
            EMIT(0xFA000000, portraitAlpha & 255);
        } else func_000e495c(0);
        func_000ead04(DIALOGUE->portrait, DIALOGUE->portraitVariant);
        if (FLAGS & 0x20) {
            left = PORTRAIT_LEFT;
            right = PORTRAIT_RIGHT;
            coordinate = PORTRAIT_RIGHT;
            sourceX = PORTRAIT_LOCAL(coordinate);
            func_0004c848(left, 5, right, 52, sourceX, 0, 0, 47, 0);
        } else func_0004cb6c(PORTRAIT_LEFT, 5, PORTRAIT_RIGHT, 52, 0, 0, 0);
        if ((u32)portraitAlpha < 255) {
            EMIT(0xE7000000, 0);
            EMIT(0xFCFFFFFF, 0xFFFCF279);
        }
    }
    if (!(D_800E7A30.flags & 0x1000) && DIALOGUE->textBuffer[0] != 0) {
        s32 x, y;
        u8 *text;
        func_000e495c(40);
        func_0004f1e8();
        D_8019E198[2] = DIALOGUE->field4B < 10 ? DIALOGUE->field4B + '0' : '0';
        D_8019E198[6] = DIALOGUE->style < 2 ? '3' : '2';
        func_0004fe04(D_8019E198);
        if (DIALOGUE->field4F == 0) {
            text = DIALOGUE->textBuffer + DIALOGUE->textOffset;
            {
                /* Keep raw and adjusted coordinates separate for KMC scheduling. */
                s32 rawX = D_800E7A36.left;
                x = TEXT_X(rawX);
            }
            y = D_800E7A36.top;
            if (!(CONTROL & 4)) y += DIALOGUE->style < 2 ? 5 : 7;
        } else {
            text = DIALOGUE->textBuffer + DIALOGUE->lineOffsets[DIALOGUE->firstLine];
            x = D_800E7A36.left;
            x = TEXT_X(x);
            y = D_800E7A36.top;
            if (!(CONTROL & 4)) y += DIALOGUE->style < 2 ? 5 : 7;
        }
        func_0004ef34(text, x, y);
    }
    if (DIALOGUE->field42 != 0 && DIALOGUE->field4F == 0) {
        s32 left, top, right, bottom, coordinate;
        func_000e495c(8);
        func_000E4FE4(0x02093576, 0, 4, DIALOGUE->field43 >> 6, 16);
        if (DIALOGUE->field42 == 1) {
            left = RIGHT_X(-15);
            top = !(CONTROL & 4) ? 38 : (DIALOGUE->style < 2 ? 33 : 31);
            right = RIGHT_X(0);
            bottom = BOTTOM_Y(0);
        } else if (DIALOGUE->field42 == 2) {
            s32 baseX, inputX, screenX, inputY, screenY;
            coordinate = DIALOGUE->field18 * 7;
            left = TEXT_X(coordinate);
            top = LINE_Y(DIALOGUE->field1C);
            baseX = DIALOGUE->field18 * 7;
            inputX = TEXT_X(baseX);
            screenX = RIGHT_X(inputX);
            right = UNRIGHT_X(screenX);
            inputY = LINE_Y(DIALOGUE->field1C);
            screenY = BOTTOM_Y(inputY);
            bottom = UNBOTTOM_Y(screenY);
        } else {
            s32 inputX, screenX, inputY, screenY;
            left = TEXT_X(0);
            top = LINE_Y(DIALOGUE->field1C + 1);
            inputX = TEXT_X(0);
            screenX = RIGHT_X(inputX);
            right = UNRIGHT_X(screenX);
            inputY = LINE_Y(DIALOGUE->field1C + 1);
            screenY = BOTTOM_Y(inputY);
            bottom = UNBOTTOM_Y(screenY);
        }
        func_0004cb6c(left, top, right, bottom, 0, 0, 0);
    }
    if (DIALOGUE->field44 != 0 && DIALOGUE->field4F == 0) {
        s32 left, top, right, bottom;
        func_000e495c(8);
        func_000E4BE0(0x02093576, 0, 5);
        /* Nine arguments: both source coordinates are on the caller's stack. */
        left = TEXT_X(0);
        top = MARKER_Y(DIALOGUE->field44+DIALOGUE->field46);
        right = TEXT_X(15);
        bottom = MARKER_BOTTOM(DIALOGUE->field44+DIALOGUE->field46);
        func_0004c848(left, top, right, bottom, MARKER_SOURCE_X, 0, 0, MARKER_SOURCE_Y(DIALOGUE->field44+DIALOGUE->field46), 0);
    }
    if (DIALOGUE->field4F != 0) {
        for (line = DIALOGUE->firstLine; line < DIALOGUE->firstLine + DIALOGUE->rows; line++) {
            if (DIALOGUE->lineFlags[line] != 0) {
                s32 left, top, right, bottom;
                func_000e495c(8);
                func_000E4BE0(0x02093576, 0, 5);
                left = TEXT_X(0);
                top = MARKER_Y(line-DIALOGUE->firstLine);
                right = TEXT_X(15);
                bottom = MARKER_BOTTOM(line-DIALOGUE->firstLine);
                func_0004c848(left, top, right, bottom, MARKER_SOURCE_X, 0, 0, MARKER_SOURCE_Y(line-DIALOGUE->firstLine), 0);
            }
        }
    }
    if (DIALOGUE->style == 0 && !(CONTROL & 4)) {
        s32 x, y;
        func_00008A74(0, 0, 320, 240);
        if (DIALOGUE->alpha == 255) func_000e495c(8);
        else {
            func_000e495c(2);
            EMIT(0xFA000000, DIALOGUE->alpha | 0xFFFFFF00);
            EMIT(0xFCFF97FF, 0xFF2CFE7F);
        }
        func_000E4DC8(0x02093576, 0, 3);
        x = DIALOGUE->pointerX; y = DIALOGUE->pointerY;
        func_0004c848(x, y, x+7, y+12,
            DIALOGUE->pointerSide*8, DIALOGUE->pointerEdge*19,
            DIALOGUE->pointerSide*8+7, DIALOGUE->pointerEdge*19+12, 0);
        func_00008A74(D_800E7A36.left, D_800E7A36.top, D_800E7A36.right, D_800E7A36.bottom);
    }
    func_000e4930();
}

#undef CONTROL
#undef FLAGS
#undef EMIT
#undef TEXT_X
#undef UNTEXT_X
#undef RIGHT_X
#undef UNRIGHT_X
#undef LINE_Y
#undef MARKER_Y
#undef MARKER_BOTTOM
#undef UNMARKER_Y
#undef MARKER_SOURCE_X
#undef MARKER_SOURCE_Y
#undef BOTTOM_Y
#undef UNBOTTOM_Y
#undef PORTRAIT_LEFT
#undef PORTRAIT_RIGHT
#undef PORTRAIT_LOCAL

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
                    bzero(DIALOGUE->lineFlags, 96);
                    bzero(DIALOGUE->lineOffsets, 192);
                    bzero(DIALOGUE->textBuffer, 768);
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
                    s32 slot = ui_set_scroll_window((s32)func_000E5968, D_800E7A36.left, D_800E7A38, 0, 0);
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
                    DIALOGUE->insert = DIALOGUE_INSERTS[*DIALOGUE->cursor++];
                    DIALOGUE->insertLimit = 99;
                    DIALOGUE->insertUsed = 0;
                    DIALOGUE->ticks += 256;
                    break;
                case '&':
                    DIALOGUE->insert = DIALOGUE_INSERTS[*DIALOGUE->cursor++];
                    DIALOGUE->insertLimit = *DIALOGUE->cursor++ - '0';
                    if (!DIALOGUE->insertLimit) DIALOGUE->insert = 0;
                    DIALOGUE->insertUsed = 0;
                    DIALOGUE->ticks += 256;
                    break;
                case '!':
                    DIALOGUE->insert = DIALOGUE_INSERTS[*DIALOGUE->cursor++];
                    DIALOGUE->insertLimit = func_000e94c4(DIALOGUE->insert);
                    if (!DIALOGUE->insertLimit) DIALOGUE->insert = 0;
                    DIALOGUE->insertUsed = 0;
                    DIALOGUE->ticks += 256;
                    break;
                case 'z':
                    DIALOGUE->insert = func_000e9440(DIALOGUE_INSERTS[*DIALOGUE->cursor++]);
                    DIALOGUE->insertLimit = 99;
                    DIALOGUE->insertUsed = 0;
                    DIALOGUE->ticks += 256;
                    break;
                case ':':
                    if (func_000e9eb0(DIALOGUE_INSERTS[*DIALOGUE->cursor++]) >= 6) {
                        DIALOGUE->insert = D_8019E190;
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

#undef APPEND

static void func_000E93A4(s32 k) {
    if ((u16)k != 1) {
        if (DIALOGUE->columns < ++DIALOGUE->field18) {
            DialogueState *s = DIALOGUE;
            s->textBuffer[s->field34++] = 10;
            s = DIALOGUE;
            s->field55++;
            s->lineOffsets[s->field55] = DIALOGUE->field34;
            DIALOGUE->field18 = k;
            DIALOGUE->field1C++;
        }
    }
}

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

s32 func_000e94c4(u8 *text)
{
    return abbreviated_length(text);
}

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
                insertion = DIALOGUE_INSERTS[*text++];
                limit = 99;
                used = 0;
                break;
            case '&':
                insertion = DIALOGUE_INSERTS[*text++];
                limit = *text++;
                used = 0;
                break;
            case '!':
                insertion = DIALOGUE_INSERTS[*text++];
                limit = abbreviated_length(insertion);
                if (limit == 0) insertion = 0;
                used = 0;
                break;
            case 'z':
                insertion = last_character(DIALOGUE_INSERTS[*text++]);
                limit = 99;
                used = 0;
                break;
            case ':':
                if (func_000e9eb0(DIALOGUE_INSERTS[*text++]) >= 6) {
                    insertion = D_8019E190;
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
                    width += func_0004f3c8((s8 *)DIALOGUE_INSERTS[*cursor++]);
                    break;
                case '&': {
                    u8 *insert = DIALOGUE_INSERTS[*cursor++];

                    copy_count = *cursor - '0';
                    strncpy(buffer, (char *)insert, copy_count);
                    cursor++;
                    width += func_0004f3c8((s8 *)buffer);
                    break;
                }
                case '!': {
                    u8 *insert = DIALOGUE_INSERTS[*cursor++];
                    copy_count = abbreviated_length(insert);
                    strncpy(buffer, (char *)insert, copy_count);
                    width += func_0004f3c8((s8 *)buffer);
                    break;
                }
                case 'z': {
                    u8 *last = last_character(DIALOGUE_INSERTS[*cursor++]);
                    if (last) width += func_0004f2e4(*last, 0);
                    cursor++;
                    break;
                }
                case 'l': cursor++; break;
                case ':':
                    if ((u32)strlen((s8 *)DIALOGUE_INSERTS[*cursor++]) >= 6)
                        width += func_0004f3c8((s8 *)D_8019E190);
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

#undef ADD_COMMAND_SPACING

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
                count += func_000e9eb0(DIALOGUE_INSERTS[*cursor++]);
                break;
            case '&': {
                s32 length = (u8)func_000e9eb0(DIALOGUE_INSERTS[*cursor++]);
                s32 limit = *cursor - '0';
                if (limit < length) length = limit;
                count += length;
                cursor++;
                break;
            }
            case '!':
                count += abbreviated_length(DIALOGUE_INSERTS[*cursor++]);
                break;
            case 'z':
                if (last_character(DIALOGUE_INSERTS[*cursor++]))
                    count++;
                break;
            case ':':
                if (func_000e9eb0(DIALOGUE_INSERTS[*cursor++]) >= 6)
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

static inline void move_axis(s16 *position, s16 *target, u16 *amount)
{
    if (*position > *target) {
        *position -= *amount;
        if (*position < *target)
            *position = *target;
    } else {
        *position += *amount;
        if (*position > *target)
            *position = *target;
    }
}

static void func_000ea184(void)
{
    DialogueMovement *movement = (DialogueMovement *)D_8019E194;

    move_axis(&movement->position.axis.x, &movement->target.axis.x, &movement->step);
    movement = (DialogueMovement *)D_8019E194;
    move_axis(&movement->position.axis.y, &movement->target.axis.y, &movement->step);
    movement = (DialogueMovement *)D_8019E194;
    if (movement->position.packed == movement->target.packed)
        movement->arrived = 1;
}

void func_000ea28c(void)
{
    u16 *right_edge = &D_800E7A30.right;
    u16 old_right = *right_edge;
    DialogueState **current = &D_8019E194;
    DialogueState *state = *current;
    u16 width = old_right - D_800E7A30.left + 1 + state->expansion * 2;
    u16 height = D_800E7A30.bottom - D_800E7A30.top + 1 + state->expansion * 2;
    u16 left = state->start.xy.x - ((u32)width >> 1);
    u16 top;

    D_800E7A30.left = left;
    top = state->start.xy.y - ((u32)height >> 1);
    *right_edge = left + width - 1;
    D_800E7A30.top = top;
    D_800E7A30.bottom = top + height - 1;
    /* The conditional style read survives even though both paths choose full opacity. */
    if (!(D_800E7AC1 & 4)) {
        switch (state->style) {
        case 0:
        case 1:
            break;
        default:
            DIALOGUE->alpha = 255;
            return;
        }
    }
    DIALOGUE->alpha = 255;
}
