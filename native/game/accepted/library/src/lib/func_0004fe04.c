#include "game/dialogue_text.h"

typedef struct CombatDrawCommand {
    u32 first;
    u32 second;
} CombatDrawCommand;

/* Preserve the observed intermediate cursor updates. */
extern CombatDrawCommand *volatile g_display_list_cursor;

#define COMBAT_DRAW_FIELD(value, shift, width) \
    (((u32)(value) & ((1u << (width)) - 1)) << (shift))

#define COMBAT_DRAW_PAIR(a, b) { \
    CombatDrawCommand *command = g_display_list_cursor++; \
    command->first = (a); \
    command->second = (b); \
}

extern u8 D_8018FC78;
extern s16 D_80190F5C;
extern s16 D_80190F5E;
extern s16 D_80190F60;
extern s16 D_80190F64;
extern s16 D_80190F66;
extern u8 *D_80190F68;
extern u8 D_80190F6C;
extern u8 D_80190F6D;
extern u8 D_80190F6E;
extern s16 D_80190F76;
extern u16 D_80190C88[][4];

extern u8 func_00042c30(void);
extern u8 func_0004f2e4(u8 code, s32 small);
extern s32 func_00050620(u8 **text);
extern u8 *func_000507e8(s32 glyph);
extern s32 func_00050ce8(s32 glyph);

#define RECT_X(x) COMBAT_DRAW_FIELD(x, 12, 12)
#define RECT_Y(y) COMBAT_DRAW_FIELD(y, 0, 12)

static __inline__ u8 *findSmallEnd(u8 *text)
{
    while (*text != 0) {
        if (*text == 0x0F) {
            return text;
        }
        text++;
    }
    return 0;
}

void func_0004fe04(u8 *text)
{
    s32 loadedPalette = -1;
    s32 handledGlyph = 0;

    while (*text != 0) {
        u8 control;
        s32 glyph;
        void *image;
        s32 small;
        s32 width;
        s32 height;
        s32 right, bottomOrTextureStep;

        control = func_00050F98(&text);
        if (control == 0) {
            break;
        }
        if (control == 0x0E) {
            u8 *scan;
            s32 hasOffset;

            /* Locate the 0x0F terminator before checking for a second-line offset. */
            D_80190F68 = findSmallEnd(text);
            if (D_80190F68 == 0) {
                break;
            }
            scan = text;
            hasOffset = 1;
            while (scan != D_80190F68) {
                if (*scan == 0x10) {
                    u8 digit;
                    s32 offset;

                    D_80190F68 = scan;
                    digit = scan[1];
                    if (digit < 'A') {
                        offset = digit - '0';
                    } else if (digit < 'a') {
                        offset = digit - ('A' - 10);
                    } else {
                        offset = digit - ('a' - 10);
                    }
                    D_80190F6C = offset;
                    goto drawSmall;
                }
                scan++;
            }
            hasOffset = 0;

        drawSmall:
            if (hasOffset != 0) {
                s16 firstLineEnd;

                D_80190F64 = D_80190F5C;
                D_80190F66 = D_80190F5E;
                if (func_0004f86c(text, &loadedPalette) != 0) {
                    handledGlyph = 1;
                }
                firstLineEnd = D_80190F64;
                text = D_80190F68 + 2;
                D_80190F68 = findSmallEnd(text);
                D_80190F64 = D_80190F5C + D_80190F6C;
                D_80190F66 = D_80190F5E + 7;
                if (func_0004f86c(text, &loadedPalette) != 0) {
                    handledGlyph = 1;
                }
                text = D_80190F68;
                if (D_80190F64 <= firstLineEnd) {
                    D_80190F5C = firstLineEnd;
                } else {
                    D_80190F5C = D_80190F64;
                }
                D_80190F76 = 0;
            } else {
                s16 lowerY = D_80190F5E + 4;

                D_80190F64 = D_80190F5C;
                D_80190F66 = lowerY;
                if (func_0004f86c(text, &loadedPalette) != 0) {
                    handledGlyph = 1;
                }
                text = D_80190F68;
                D_80190F76 = 0;
                D_80190F5C = D_80190F64;
            }
            goto advance;
        }

        D_80190F76 = func_0004f2e4(*text, D_8018FC78);
        glyph = (s16)func_00050620(&text);
        if (glyph < 0 || D_80190F5C >= 320 || D_80190F5E >= 240) {
            goto advance;
        }

        image = func_000507e8(glyph);
        {
            CombatDrawCommand *draw = g_display_list_cursor;

            g_display_list_cursor = draw + 1;
            draw[0].first = 0xE7000000;
            draw[0].second = 0;
            if (D_80190F6E == 0 && D_80190F6D != loadedPalette) {
                u8 palette = D_80190F6D;

                g_display_list_cursor = draw + 2;
                draw[1].first = 0xFD100000;
                draw[1].second = (u32)D_80190C88[palette];
                g_display_list_cursor = draw + 3;
                draw[2].first = 0xE8000000;
                draw[2].second = 0;
                g_display_list_cursor = draw + 4;
                draw[3].first = 0xF5000100;
                draw[3].second = 0x07000000;
                g_display_list_cursor = draw + 5;
                draw[4].first = 0xE6000000;
                draw[4].second = 0;
                g_display_list_cursor = draw + 6;
                draw[5].first = 0xF0000000;
                draw[5].second = 0x0703C000;
                g_display_list_cursor = draw + 7;
                draw[6].first = 0xE7000000;
                draw[6].second = 0;
                loadedPalette = palette;
            }
        }

        small = func_00050ce8(glyph);
        {
            CombatDrawCommand *draw = g_display_list_cursor;

            g_display_list_cursor = draw + 1;
            draw[0].first = 0xFD500000;
            draw[0].second = (u32)image;
            g_display_list_cursor = draw + 2;
            draw[1].first = 0xF5500000;
            draw[1].second = small == 0 ? 0x07010040 : 0x0700C040;
        }
        {
            CombatDrawCommand *draw = g_display_list_cursor;

            g_display_list_cursor = draw + 1;
            draw[0].first = 0xE6000000;
            draw[0].second = 0;
            g_display_list_cursor = draw + 2;
            draw[1].first = 0xF3000000;
            draw[1].second = small == 0 ? 0x07037800 : 0x0701F800;
        }
        {
            CombatDrawCommand *draw = g_display_list_cursor;

            g_display_list_cursor = draw + 1;
            draw[0].first = 0xE7000000;
            draw[0].second = 0;
            g_display_list_cursor = draw + 2;
            draw[1].first = 0xF5400200;
            draw[1].second = small == 0 ? 0x00010040 : 0x0000C040;
        }
        COMBAT_DRAW_PAIR(0xF2000000, small == 0 ? 0x0003C034 : 0x0003C01C);
        if (small == 0) {
            width = 11;
            height = 14;
        } else {
            height = 8;
            width = 8;
        }

        if (func_00042c30() == 0) {
            right = (D_80190F5C + width) * 4;
            if (right < 0) {
                goto doneGlyph;
            }
            bottomOrTextureStep = (D_80190F5E + height) * 4;
            if (bottomOrTextureStep < 0) {
                goto doneGlyph;
            }
            if (D_80190F5C * 4 >= 1280 || D_80190F5E * 4 >= 960) {
                goto doneGlyph;
            }
            {
                /* This plain read lets KMC schedule the extent copy in the clip guard. */
                CombatDrawCommand *draw = *(CombatDrawCommand **)&g_display_list_cursor;
                CombatDrawCommand *rect;
                s32 clipRight = right;
                s32 clipBottom;
                u32 rightField;

                g_display_list_cursor = draw + 1;
                draw[0].first = 0xE7000000;
                draw[0].second = 0;
                rect = draw + 1;
                g_display_list_cursor = draw + 2;
                if (clipRight > 1280) {
                    clipRight = 1280;
                }
                rightField = RECT_X(clipRight);
                clipBottom = bottomOrTextureStep;
                if (clipBottom > 960) {
                    clipBottom = 960;
                }
                rect->first = rightField | ((RECT_Y(clipBottom) | 0xE4000000) & 0xFF000FFFu);
                rect->second =
                    (D_80190F5C * 4 < 0 ? 0 : RECT_X(D_80190F5C * 4)) |
                    (D_80190F5E * 4 < 0 ? 0 : RECT_Y(D_80190F5E * 4));
            }
            COMBAT_DRAW_PAIR(0xE1000000,
                (D_80190F5C * 4 < 0 ? (u32)-(D_80190F5C * 4) << 19 : 0) |
                (D_80190F5E * 4 < 0 ? ((-(D_80190F5E * 4)) * 8) & 0xFFFF : 0));
            {
                CombatDrawCommand *draw = g_display_list_cursor;

                g_display_list_cursor = draw + 1;
                draw[0].first = 0xF1000000;
                draw[0].second = 0x04000400;
                g_display_list_cursor = draw + 2;
                draw[1].first = 0xE7000000;
                draw[1].second = 0;
            }
        } else {
            s32 left;
            s32 top;
            u32 lowerRight;
            u32 upperLeft;
            CombatDrawCommand *draw = g_display_list_cursor;

            left = D_80190F5C;
            top = D_80190F5E;
            g_display_list_cursor = draw + 1;
            g_display_list_cursor = draw + 2;
            {
                u32 lowerX = RECT_X((left + width) * 8);
                u32 lowerY = RECT_Y((top + height) * 8) | 0xE4000000;
                /* The two scale paths share this temporary for KMC allocation. */
                bottomOrTextureStep = 0x02000200;

                lowerX |= lowerY;
                /* KMC barrier: preserves packed corner scheduling and register allocation. */
                do {
                    lowerRight = lowerX;
                } while (0);
            }
            upperLeft = RECT_X(left * 8) | RECT_Y(top * 8);
            draw[0].first = 0xE7000000;
            draw[0].second = 0;
            draw[1].first = lowerRight;
            draw[1].second = upperLeft;
            g_display_list_cursor = draw + 3;
            draw[2].first = 0xE1000000;
            draw[2].second = 0;
            g_display_list_cursor = draw + 4;
            draw[3].first = 0xF1000000;
            draw[3].second = bottomOrTextureStep;
            g_display_list_cursor = draw + 5;
            draw[4].first = 0xE7000000;
            draw[4].second = 0;
        }

    doneGlyph:
        handledGlyph = 1;
    advance:
        D_80190F5C += D_80190F76 + D_80190F60;
    }
    if (handledGlyph != 0) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
    if (D_8018FC78 != 0) {
        D_8018FC78 = 0;
    }
}
