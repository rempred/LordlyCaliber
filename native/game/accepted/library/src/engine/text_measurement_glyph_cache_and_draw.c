/*
 * Measure formatted text and draw glyphs through the display list.
 * func_00050620 selects a glyph bank and index. The TextNode list caches
 * the decoded data used by func_0004fe04.
 */
#include "common/types.h"
#include "game/dialogue_text.h"
#include "game/display_list_cursor.h"

typedef struct TextNode {
    struct TextNode *next;
    struct TextNode *prev;
    u8 data[0x70];
    u16 id;
    u8 value;
    u8 pad7B[5];
} TextNode;

static void *D_8018FC68 = 0;
u8 D_8018FC6C = 0;
static u8 *D_8018FC70 = 0;
static u8 *D_8018FC74 = 0;
u8 D_8018FC78 = 0;
static u32 sTextStatePadding = 0;

static CombatDrawCommand D_8018FC80[] = {
    { 0xE7000000, 0x00000000 },
    { 0xD7000000, 0x00000000 },
    { 0xD9000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000C00, 0x00000000 },
    { 0xE3000D01, 0x00000000 },
    { 0xE3000F00, 0x00000000 },
    { 0xE3001001, 0x00008000 },
    { 0xFCFFFFFF, 0xFFFCF279 },
    { 0xE200001C, 0x0F0A4000 },
    { 0xE3001201, 0x00000000 },
    { 0xF9000000, 0xFFFFFF01 },
    { 0xE2001E01, 0x00000001 },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};
static CombatDrawCommand D_8018FD10[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE3001201, 0x00002000 },
    { 0xFCFFFFFF, 0xFFFE793C },
    { 0xE200001C, 0x0F0A4000 },
    { 0xE2001E01, 0x00000000 },
    { 0xE3000C00, 0x00080000 },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};

extern TextNode *D_80190F4C;
extern TextNode *D_80190F48;
extern u8 *D_80190F50;
extern u32 D_80190F40;
extern u32 D_80190F44;
extern u16 *D_80190F54;
extern s32 D_80190F70;
extern s32 D_80190F78;
extern s16 D_80190F58;
extern s16 D_80190F5A;
extern s16 D_80190F5C;
extern s16 D_80190F5E;
extern s16 D_80190F74;
extern u8 *D_80190F68;
extern u8 D_80190F6C;
extern s16 D_80190F60;
extern s16 D_80190F62;
extern s16 D_80190F64;
extern s16 D_80190F66;
extern u8 D_80190F6D;
extern u8 D_80190F6E;
extern s16 D_80190F76;
extern const u16 D_80190C88[][4];

unsigned int func_0002E128(unsigned int resource);
void func_0002de50(unsigned int, unsigned char *, unsigned int);
u32 resource_read_header_size(u32 handle);
void *resource_alloc_mode1_wrapper(u32 size);
void bzero(void *p, s32 n);
void *resource_free(void *p);
s32 func_00051450(u8 c);
s32 func_00051400(u8 **cursor);
u8 func_00042c30(void);

static void func_0004ef7c(s32 node_count);
static void func_0004f254(void);
void func_0004f2ac(u8 *text, s32 x, s32 y);
s32 func_00050620(u8 **cursor);
u8 *func_000507e8(s32 id);
static u8 *func_00050c3c(s32 id);
static s32 func_00050ce8(s32 id);
static u8 *func_00050d20(s32 id);

void func_0004ef10(void)
{
}

void func_0004ef18(void)
{
    func_0004f254();
}

void func_0004ef34(void *text, s32 x, s32 y)
{
    func_0004f2ac(text, x, y);
}

void func_0004ef50(void)
{
}

void func_0004ef58(void)
{
}

void func_0004ef60(void)
{
    func_0004ef7c(0x100);
}

static void func_0004ef7c(s32 node_count)
{
    s32 i;
    D_8018FC6C = 0;
    D_80190F40 = func_0002E128(0x0218C4FA);
    D_80190F70 = resource_read_header_size(0x0218C450);
    D_80190F78 = resource_read_header_size(0x0218DE48);
    D_80190F44 = resource_read_header_size(0x0216C9DE);
    D_80190F48 = D_8018FC68 =
        resource_alloc_mode1_wrapper(node_count * sizeof(TextNode) + 0x200 +
            ((D_80190F70 + 7) & ~7) + ((D_80190F78 + 7) & ~7) + D_80190F44);
    for (i = 0; i < node_count; i++) {
        TextNode *node = D_80190F48;
        node->value = 0;
        node->next = node - 1;
        node->prev = node + 1;
        node->id = 0x1FFF;
        D_80190F48++;
    }
    D_80190F48 = D_8018FC68;
    D_80190F48->next = 0;
    D_80190F4C = (TextNode *)D_8018FC68 + (node_count - 1);
    D_80190F4C->prev = 0;
    D_80190F50 = (u8 *)((TextNode *)D_8018FC68 + node_count);
    bzero(D_80190F50, 0x200);
    D_8018FC70 = D_80190F50 + 0x200;
    func_0002de50(func_0002E128(0x0218C450), D_8018FC70, D_80190F70);
    D_8018FC74 = D_80190F50 + (((D_80190F70 + 7) & ~7) + 0x200);
    func_0002de50(func_0002E128(0x0218DE48), D_8018FC74, D_80190F78);
    D_80190F54 = (u16 *)(D_80190F50 + (((D_80190F70 + 7) & ~7) + 0x200) +
                                    ((D_80190F78 + 7) & ~7));
    func_0002de50(func_0002E128(0x0216C9DE), (u8 *)D_80190F54, D_80190F44);
    func_0004f254();
}

void func_0004f1bc(void)
{
    D_8018FC68 = resource_free(D_8018FC68);
}

void func_0004f1e8(void)
{
    CombatDrawCommand *command = gTitleCardDisplayListCursor++;
    command->first = 0xDE000000;
    command->second = (u32)D_8018FC80;
    func_0004f254();
}

void func_0004f228(void)
{
    CombatDrawCommand *command = gTitleCardDisplayListCursor++;
    command->first = 0xDE000000;
    command->second = (u32)D_8018FD10;
}

static void func_0004f254(void)
{
    D_80190F76 = 0;
    D_80190F62 = 0;
    D_80190F60 = 0;
    D_80190F5A = 0;
    D_80190F58 = 0;
    D_80190F5E = 0;
    D_80190F5C = 0;
    D_80190F6E = 0;
    D_80190F6D = 0;
    D_80190F74 = -1;
}

void func_0004f2ac(u8 *text, s32 x, s32 y)
{
    D_80190F58 = x;
    D_80190F5C = x;
    D_80190F5A = y;
    D_80190F5E = y;
    func_0004fe04(text);
}

u8 func_0004f2e4(u8 c, s32 alt)
{
    u8 *p;
    if (c < 0x11) {
        return 0;
    }
    if (func_00051450(c)) {
        return 0xB;
    }
    if (D_80190F74 != -1) {
        if (!alt) {
            p = D_8018FC70 + D_80190F74;
        } else {
            p = D_8018FC74 + D_80190F74;
        }
    } else if (!alt) {
        if (c >= 0x80) {
            p = D_8018FC70 + c;
        } else {
            p = (u8 *)((u32)c + (u32)D_8018FC70);
            return p[0x10];
        }
    } else {
        if (c < 0x80) {
            p = (u8 *)((u32)c + (u32)D_8018FC74);
            return p[0x10];
        }
        p = D_8018FC74 + c;
    }
    return *p;
}

static inline u8 *find_small_end(u8 *scan)
{
    while (*scan) {
        if (*scan == 0x0F) return scan;
        ++scan;
    }
    return 0;
}

u16 func_0004f3c8(s8 *input)
{
    u16 width = 0;
    u16 spacing = 0;
    u8 *text = (u8 *)input;
    u16 total = 0;
    u8 small = 0;

    for (; *text != 0; ++text) {
        u8 code = *text;
        if (code == 0x0E) {
            small = 1;
            continue;
        }
        if (code == 0x0F) {
            small = 0;
            continue;
        }
        if (((code == 10) | (code == 13)) || code == 12) continue;
        if (code == 9) {
            total = total / (spacing + 11) + 1;
            total = ((total + 3) & ~3) * (spacing + 11);
            width = 0;
        } else if (code == 8) {
            total -= width + spacing;
        } else if (code == '{') {
            ++text;
            width = 0;
            switch (*text) {
            case 'T':
            case 't': {
                u16 index = func_00051400(&text);
                u8 *widths;
                if (!small) widths = D_8018FC70;
                else widths = D_8018FC74;
                width = ((u8 *)((u32)index + (u32)widths))[-1];
                break;
            }
            case 'H':
            case 'h':
                spacing = func_00051400(&text);
                break;
            default:
                do { ++text; } while (*text != '}');
                break;
            }
        } else if (func_00051450(code)) {
            width = 11;
            ++text;
        } else if (!small) {
            if (*text >= 0x80) width = D_8018FC70[*text];
            else width = ((u8 *)((u32)*text + (u32)D_8018FC70))[0x10];
        } else {
            u8 *scan;
            int has_offset;
            width = 0;
            D_80190F68 = find_small_end(text);
            if (!D_80190F68) {
                small = 0;
                continue;
            }
            has_offset = 1;
            for (scan = text; scan != D_80190F68; ++scan) {
                if (*scan == 0x10) {
                    u8 digit;
                    D_80190F68 = scan;
                    digit = scan[1];
                    {
                        int offset;
                        if (digit < 'A') offset = digit - '0';
                        else if (digit < 'a') offset = digit - ('A' - 10);
                        else offset = digit - ('a' - 10);
                        D_80190F6C = offset;
                    }
                    goto measure;
                }
            }
            has_offset = 0;
        measure:
            if (has_offset) {
                u8 first_width;
                while (text != D_80190F68) {
                    s32 glyph_width;
                    if (*text >= 0x80)
                        glyph_width = D_8018FC74[*text];
                    else
                        glyph_width = ((u8 *)((u32)*text + (u32)D_8018FC74))[0x10];
                    width += glyph_width;
                    ++text;
                }
                text = D_80190F68 + 2;
                first_width = width;
                D_80190F68 = find_small_end(text);
                width = D_80190F6C;
                while (text != D_80190F68) {
                    s32 glyph_width;
                    if (*text >= 0x80)
                        glyph_width = D_8018FC74[*text];
                    else
                        glyph_width = ((u8 *)((u32)*text + (u32)D_8018FC74))[0x10];
                    width += glyph_width;
                    ++text;
                }
                text = D_80190F68;
                {
                    u8 second_width = width;
                    if (first_width < second_width)
                        width = second_width;
                    else
                        width = first_width;
                }
            } else {
                while (text != D_80190F68) {
                    s32 glyph_width;
                    if (*text >= 0x80)
                        glyph_width = D_8018FC74[*text];
                    else
                        glyph_width = ((u8 *)((u32)*text + (u32)D_8018FC74))[0x10];
                    width += glyph_width;
                    ++text;
                }
                text = D_80190F68;
            }
        }
        total += width + spacing;
    }
    return total;
}

#define TEXT_PAIR(a, b) { \
    CombatDrawCommand *command = gTitleCardDisplayListCursor++; \
    command->first = (a); \
    command->second = (b); \
}

#define RECT_X(x) COMBAT_DRAW_FIELD(x, 12, 12)
#define RECT_Y(y) COMBAT_DRAW_FIELD(y, 0, 12)

s32 func_0004f86c(u8 *text, s32 *loadedPalette)
{
    s32 handledGlyph = 0;

    for (; *text != 0; D_80190F64 += D_80190F76 + D_80190F60) {
        s32 glyph;
        void *image;
        s32 small;
        s32 width;
        s32 height;
        s32 right, bottomOrTextureStep;

        if (text == D_80190F68) {
            break;
        }

        D_80190F76 = func_0004f2e4(*text, D_8018FC78);
        glyph = (s16)func_00050620(&text);
        if (glyph < 0 || D_80190F64 >= 320 || D_80190F66 >= 240) {
            continue;
        }

        image = func_000507e8(glyph);
        {
            CombatDrawCommand *draw = gTitleCardDisplayListCursor;

            gTitleCardDisplayListCursor = draw + 1;
            draw[0].first = 0xE7000000;
            draw[0].second = 0;
            if (D_80190F6E == 0 && D_80190F6D != *loadedPalette) {
                u8 palette = D_80190F6D;

                gTitleCardDisplayListCursor = draw + 2;
                draw[1].first = 0xFD100000;
                draw[1].second = (u32)D_80190C88[palette];
                gTitleCardDisplayListCursor = draw + 3;
                draw[2].first = 0xE8000000;
                draw[2].second = 0;
                gTitleCardDisplayListCursor = draw + 4;
                draw[3].first = 0xF5000100;
                draw[3].second = 0x07000000;
                gTitleCardDisplayListCursor = draw + 5;
                draw[4].first = 0xE6000000;
                draw[4].second = 0;
                gTitleCardDisplayListCursor = draw + 6;
                draw[5].first = 0xF0000000;
                draw[5].second = 0x0703C000;
                gTitleCardDisplayListCursor = draw + 7;
                draw[6].first = 0xE7000000;
                draw[6].second = 0;
                *loadedPalette = palette;
            }
        }

        small = func_00050ce8(glyph);
        {
            CombatDrawCommand *draw = gTitleCardDisplayListCursor;

            gTitleCardDisplayListCursor = draw + 1;
            draw[0].first = 0xFD500000;
            draw[0].second = (u32)image;
            gTitleCardDisplayListCursor = draw + 2;
            draw[1].first = 0xF5500000;
            draw[1].second = small == 0 ? 0x07010040 : 0x0700C040;
        }
        {
            CombatDrawCommand *draw = gTitleCardDisplayListCursor;

            gTitleCardDisplayListCursor = draw + 1;
            draw[0].first = 0xE6000000;
            draw[0].second = 0;
            gTitleCardDisplayListCursor = draw + 2;
            draw[1].first = 0xF3000000;
            draw[1].second = small == 0 ? 0x07037800 : 0x0701F800;
        }
        {
            CombatDrawCommand *draw = gTitleCardDisplayListCursor;

            gTitleCardDisplayListCursor = draw + 1;
            draw[0].first = 0xE7000000;
            draw[0].second = 0;
            gTitleCardDisplayListCursor = draw + 2;
            draw[1].first = 0xF5400200;
            draw[1].second = small == 0 ? 0x00010040 : 0x0000C040;
        }
        TEXT_PAIR(0xF2000000, small == 0 ? 0x0003C034 : 0x0003C01C);
        if (small == 0) {
            width = 11;
            height = 14;
        } else {
            height = 8;
            width = 8;
        }

        if (func_00042c30() == 0) {
            right = (D_80190F64 + width) * 4;
            if (right < 0 || (bottomOrTextureStep = (D_80190F66 + height) * 4) < 0 ||
                D_80190F64 * 4 >= 1280 || D_80190F66 * 4 >= 960) {
                goto doneGlyph;
            }
            {
                /* This plain read lets KMC schedule the extent copy in the clip guard. */
                CombatDrawCommand *draw = *(CombatDrawCommand **)&gTitleCardDisplayListCursor;
                CombatDrawCommand *rect;
                s32 clipRight = right;
                s32 clipBottom;
                u32 rightField;

                gTitleCardDisplayListCursor = draw + 1;
                draw[0].first = 0xE7000000;
                draw[0].second = 0;
                rect = draw + 1;
                gTitleCardDisplayListCursor = draw + 2;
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
                    (D_80190F64 * 4 < 0 ? 0 : RECT_X(D_80190F64 * 4)) |
                    (D_80190F66 * 4 < 0 ? 0 : RECT_Y(D_80190F66 * 4));
            }
            TEXT_PAIR(0xE1000000,
                (D_80190F64 * 4 < 0 ? (u32)-(D_80190F64 * 4) << 19 : 0) |
                (D_80190F66 * 4 < 0 ? ((-(D_80190F66 * 4)) * 8) & 0xFFFF : 0));
            {
                CombatDrawCommand *draw = gTitleCardDisplayListCursor;

                gTitleCardDisplayListCursor = draw + 1;
                draw[0].first = 0xF1000000;
                draw[0].second = 0x04000400;
                gTitleCardDisplayListCursor = draw + 2;
                draw[1].first = 0xE7000000;
                draw[1].second = 0;
            }
        } else {
            s32 left;
            s32 top;
            u32 lowerRight;
            u32 upperLeft;
            CombatDrawCommand *draw = gTitleCardDisplayListCursor;

            left = D_80190F64;
            top = D_80190F66;
            gTitleCardDisplayListCursor = draw + 1;
            gTitleCardDisplayListCursor = draw + 2;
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
            gTitleCardDisplayListCursor = draw + 3;
            draw[2].first = 0xE1000000;
            draw[2].second = 0;
            gTitleCardDisplayListCursor = draw + 4;
            draw[3].first = 0xF1000000;
            draw[3].second = bottomOrTextureStep;
            gTitleCardDisplayListCursor = draw + 5;
            draw[4].first = 0xE7000000;
            draw[4].second = 0;
        }

    doneGlyph:
        handledGlyph = 1;
    }
    return handledGlyph;
}

void func_0004fe04(u8 *text)
{
    s32 loadedPalette = -1;
    s32 handledGlyph = 0;

    for (; *text != 0; D_80190F5C += D_80190F76 + D_80190F60) {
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
            D_80190F68 = find_small_end(text);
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
                D_80190F68 = find_small_end(text);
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
            continue;
        }

        D_80190F76 = func_0004f2e4(*text, D_8018FC78);
        glyph = (s16)func_00050620(&text);
        if (glyph < 0 || D_80190F5C >= 320 || D_80190F5E >= 240) {
            continue;
        }

        image = func_000507e8(glyph);
        {
            CombatDrawCommand *draw = gTitleCardDisplayListCursor;

            gTitleCardDisplayListCursor = draw + 1;
            draw[0].first = 0xE7000000;
            draw[0].second = 0;
            if (D_80190F6E == 0 && D_80190F6D != loadedPalette) {
                u8 palette = D_80190F6D;

                gTitleCardDisplayListCursor = draw + 2;
                draw[1].first = 0xFD100000;
                draw[1].second = (u32)D_80190C88[palette];
                gTitleCardDisplayListCursor = draw + 3;
                draw[2].first = 0xE8000000;
                draw[2].second = 0;
                gTitleCardDisplayListCursor = draw + 4;
                draw[3].first = 0xF5000100;
                draw[3].second = 0x07000000;
                gTitleCardDisplayListCursor = draw + 5;
                draw[4].first = 0xE6000000;
                draw[4].second = 0;
                gTitleCardDisplayListCursor = draw + 6;
                draw[5].first = 0xF0000000;
                draw[5].second = 0x0703C000;
                gTitleCardDisplayListCursor = draw + 7;
                draw[6].first = 0xE7000000;
                draw[6].second = 0;
                loadedPalette = palette;
            }
        }

        small = func_00050ce8(glyph);
        {
            CombatDrawCommand *draw = gTitleCardDisplayListCursor;

            gTitleCardDisplayListCursor = draw + 1;
            draw[0].first = 0xFD500000;
            draw[0].second = (u32)image;
            gTitleCardDisplayListCursor = draw + 2;
            draw[1].first = 0xF5500000;
            draw[1].second = small == 0 ? 0x07010040 : 0x0700C040;
        }
        {
            CombatDrawCommand *draw = gTitleCardDisplayListCursor;

            gTitleCardDisplayListCursor = draw + 1;
            draw[0].first = 0xE6000000;
            draw[0].second = 0;
            gTitleCardDisplayListCursor = draw + 2;
            draw[1].first = 0xF3000000;
            draw[1].second = small == 0 ? 0x07037800 : 0x0701F800;
        }
        {
            CombatDrawCommand *draw = gTitleCardDisplayListCursor;

            gTitleCardDisplayListCursor = draw + 1;
            draw[0].first = 0xE7000000;
            draw[0].second = 0;
            gTitleCardDisplayListCursor = draw + 2;
            draw[1].first = 0xF5400200;
            draw[1].second = small == 0 ? 0x00010040 : 0x0000C040;
        }
        TEXT_PAIR(0xF2000000, small == 0 ? 0x0003C034 : 0x0003C01C);
        if (small == 0) {
            width = 11;
            height = 14;
        } else {
            height = 8;
            width = 8;
        }

        if (func_00042c30() == 0) {
            right = (D_80190F5C + width) * 4;
            if (right < 0 || (bottomOrTextureStep = (D_80190F5E + height) * 4) < 0 ||
                D_80190F5C * 4 >= 1280 || D_80190F5E * 4 >= 960) {
                goto doneGlyph;
            }
            {
                /* This plain read lets KMC schedule the extent copy in the clip guard. */
                CombatDrawCommand *draw = *(CombatDrawCommand **)&gTitleCardDisplayListCursor;
                CombatDrawCommand *rect;
                s32 clipRight = right;
                s32 clipBottom;
                u32 rightField;

                gTitleCardDisplayListCursor = draw + 1;
                draw[0].first = 0xE7000000;
                draw[0].second = 0;
                rect = draw + 1;
                gTitleCardDisplayListCursor = draw + 2;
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
            TEXT_PAIR(0xE1000000,
                (D_80190F5C * 4 < 0 ? (u32)-(D_80190F5C * 4) << 19 : 0) |
                (D_80190F5E * 4 < 0 ? ((-(D_80190F5E * 4)) * 8) & 0xFFFF : 0));
            {
                CombatDrawCommand *draw = gTitleCardDisplayListCursor;

                gTitleCardDisplayListCursor = draw + 1;
                draw[0].first = 0xF1000000;
                draw[0].second = 0x04000400;
                gTitleCardDisplayListCursor = draw + 2;
                draw[1].first = 0xE7000000;
                draw[1].second = 0;
            }
        } else {
            s32 left;
            s32 top;
            u32 lowerRight;
            u32 upperLeft;
            CombatDrawCommand *draw = gTitleCardDisplayListCursor;

            left = D_80190F5C;
            top = D_80190F5E;
            gTitleCardDisplayListCursor = draw + 1;
            gTitleCardDisplayListCursor = draw + 2;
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
            gTitleCardDisplayListCursor = draw + 3;
            draw[2].first = 0xE1000000;
            draw[2].second = 0;
            gTitleCardDisplayListCursor = draw + 4;
            draw[3].first = 0xF1000000;
            draw[3].second = bottomOrTextureStep;
            gTitleCardDisplayListCursor = draw + 5;
            draw[4].first = 0xE7000000;
            draw[4].second = 0;
        }

    doneGlyph:
        handledGlyph = 1;
    }
    if (handledGlyph != 0) {
        TEXT_PAIR(0xE7000000, 0);
    }
    if (D_8018FC78 != 0) {
        D_8018FC78 = 0;
    }
}

void func_00050604(void)
{
    D_80190F6E = 1;
}

void func_00050614(void)
{
    D_80190F6E = 0;
}

static __inline__ s16 glyph_index(u16 code)
{
    s32 low, high;
    if (code == 0x8140) return -1;
    low = 0;
    high = D_80190F44 >> 1;
    while (low < high) {
        s32 mid = (low + high) >> 1;
        if (D_80190F54[mid] < code) low = mid + 1;
        else high = mid;
    }
    if (D_80190F54[low] == code) return low + 0x200;
    return -1;
}

static __inline__ void select_single_byte_bank(void)
{
    if (D_8018FC78) {
        D_80190F40 = func_0002E128(0x0218def2);
    } else {
        D_80190F40 = func_0002E128(0x0218c4fa);
    }
}

s32 func_00050620(u8 **cursor)
{
    s16 glyph;

    if (func_00051450(**cursor)) {
        u16 code;
        if (!D_8018FC6C) {
            D_8018FC6C = 1;
            D_80190F40 = func_0002E128(0x0216e296);
        }
        code = *(*cursor)++ << 8;
        code |= *(*cursor)++;
        return (s16)glyph_index(code);
    } else {
        if (D_8018FC6C == 1) {
            D_8018FC6C = 0;
            select_single_byte_bank();
        } else {
            select_single_byte_bank();
        }
        if (D_80190F74 != -1) {
            glyph = D_80190F74;
            D_80190F74 = -1;
        } else {
            u8 byte = *(*cursor)++;
            if (byte >= 128) {
                glyph = byte;
            } else {
                glyph = byte + 16;
            }
        }
        if (D_8018FC78) {
            glyph += 0x100;
        }
    }
    return (s16)glyph;
}

u8 *func_000507e8(s32 id)
{
    if (id >= 0x1000) {
        return 0;
    }
    if ((D_80190F50[id >> 3] >> (id & 7)) & 1) {
        return func_00050c3c(id);
    }
    return func_00050d20(id);
}

u16 func_0005084c(u16 c)
{
    u16 hi = (c & 0x7F7F) >> 8;
    u16 lo = c & 0x7F;
    s32 h;
    if (hi & 1) {
        lo += 0x1F;
    } else {
        lo += 0x7D;
    }
    if (lo >= 0x7F) {
        lo++;
    }
    h = (hi - 0x21) >> 1;
    hi = h + 0x81;
    if (hi >= 0xA0) {
        hi = h + 0xC1;
    }
    return lo | (hi << 8);
}

int func_000508b0(u16 code)
{
    u16 lead = code >> 8;
    u16 trail = code & 0xff;
    unsigned int value;

    if (lead >= 0xe0) {
        lead -= 0x40;
    }
    lead = ((lead - 0x81U) << 1) + 0x21;
    if (trail >= 0x80) {
        trail--;
    }
    if (trail >= 0x9e) {
        lead++;
        trail -= 0x7d;
    } else {
        trail -= 0x1f;
    }
    value = (u16)(trail | (lead << 8));
    return (value & 0xffff) | 0x8080;
}

void func_00050918(u8 *input, u8 *output)
{
    int saved = D_8018FC6C;
    struct {
        u8 *input;
        u8 unknown_04[12];
    } cursor;
    int value;

    /* The cursor's observed home is sp+0x10. This local carrier preserves
     * the retail frame; its unused bytes do not establish parser fields. */
    cursor.input = input;
    if (saved == 1) {
        D_8018FC6C = 0;
    }
    while (*cursor.input != 0) {
        if (*cursor.input == '{') {
            cursor.input++;
            *output++ = func_00051400(&cursor.input) - 1;
            cursor.input++;
        } else {
            value = (short)func_00050620(&cursor.input);
            if (value >= 0) {
                *output = value;
            } else {
                *output = 0x30;
            }
            output++;
        }
    }
    *output = 0xFF;
    D_8018FC6C = saved;
}

void func_000509f4(u8 *input, u8 *output)
{
    u8 *start = output;
    u8 value;
    int character;

    while ((value = *input) != 0xFF) {
        if (value < 0x30) {
            if (output - start >= 8) {
                break;
            }
            *output++ = '{';
            *output++ = 'T';
            *output++ = (*input + 1) / 10 + '0';
            *output++ = (*input + 1) % 10 + '0';
            *output = '}';
        } else {
            if (output - start >= 13) {
                break;
            }
            character = value - 0x10;
            if (character == '{' || character >= 0x7F) {
                *output = '.';
            } else {
                *output = value - 0x10;
            }
        }
        input++;
        output++;
    }
    *output = 0;
}

static void func_00050b08(s32 src, u8 *dst)
{
    s32 position = 0;
    s32 i;
    for (i = 0; i < 56; i++) {
        s32 byte_index = position >> 2;
        s32 shift = (position & 3) * 2;
        u8 *source = (u8 *)src + byte_index;
        s32 packed = (source[0] << shift) | (source[1] >> (8 - shift));
        switch (i & 3) {
        case 0:
            position += 4;
            dst[0] = ((packed >> 2) & 0x30) | ((packed >> 4) & 3);
            dst[1] = ((packed << 2) & 0x30) | (packed & 3);
            break;
        case 1:
            position += 4;
            dst[2] = ((packed >> 2) & 0x30) | ((packed >> 4) & 3);
            dst[3] = ((packed << 2) & 0x30) | (packed & 3);
            break;
        case 2:
            position += 3;
            dst[4] = ((packed >> 2) & 0x30) | ((packed >> 4) & 3);
            dst[5] = (packed << 2) & 0x30;
            break;
        case 3:
            dst[6] = 0;
            dst[7] = 0;
            dst += 8;
            break;
        }
    }
}

static u8 *func_00050c3c(s32 id)
{
    TextNode *n;
    for (n = D_80190F4C; n != ((void *)0); n = n->next) {
        if (n->id == id) {
            if (n->next == ((void *)0)) {
                TextNode *prev = n->prev;
                TextNode *old = D_80190F4C;
                D_80190F4C = n;
                D_80190F48 = prev;
                prev->next = ((void *)0);
                old->prev = n;
                n->prev = ((void *)0);
                n->next = old;
            } else if (n->prev != ((void *)0)) {
                TextNode *prev;
                TextNode *next;
                TextNode *old;
                n->next->prev = n->prev;
                prev = n->prev;
                next = n->next;
                old = D_80190F4C;
                D_80190F4C = n;
                prev->next = next;
                old->prev = n;
                n->next = old;
                n->prev = ((void *)0);
            }
            return n->data;
        }
    }
    return ((void *)0);
}

static s32 func_00050ce8(s32 id)
{
    TextNode *p;
    for (p = D_80190F4C; p != ((void *)0); p = p->next) {
        if (p->id == id) {
            return p->value;
        }
    }
    return 0;
}

static u8 *func_00050d20(s32 id)
{
    u8 storage[0x38];
    u8 *buffer;
    s32 source_offset = 0;
    TextNode *tail, *head, *previous;
    u16 old_id = D_80190F48->id;
    int narrow;
    u32 parity;

    if (old_id < 0x1000) {
        D_80190F50[old_id >> 3] &= ~(1 << (old_id & 7));
    }
    D_80190F50[id >> 3] |= 1 << (id & 7);
    tail = D_80190F48;
    head = D_80190F4C;
    previous = tail->prev;
    D_80190F4C = tail;
    D_80190F48 = previous;
    previous->next = 0;
    head->prev = tail;
    tail->next = head;
    tail->prev = 0;
    tail->id = id;

    buffer = (u8 *)((u32)(storage + 15) & ~15U);
    narrow = 0;
    if (id >= 0x200) {
        id -= 0x200;
    } else if (id >= 0x100) {
        id -= 0x100;
        narrow = 1;
    }
    if (!narrow) {
        source_offset = D_80190F40 + id * 39U;
        func_0002de50((u32)source_offset & ~1U, buffer, 40);
        parity = (u32)source_offset & 1;
        func_00050b08((u32)buffer | parity, D_80190F4C->data);
        D_80190F4C->value = 0;
    } else {
        u8 *out;
        s32 i;
        source_offset = D_80190F40 + id * 16;
        func_0002de50(source_offset, buffer, 16);
        source_offset = 0;
        out = D_80190F4C->data;
        for (i = 0; i < 32; i++) {
            s32 byte = buffer[source_offset];
            switch (i & 3) {
            case 0:
                source_offset++;
                out[0] = ((byte >> 2) & 0x30) | ((byte >> 4) & 3);
                out[1] = ((byte << 2) & 0x30) | (byte & 3);
                break;
            case 1:
                source_offset++;
                out[2] = ((byte >> 2) & 0x30) | ((byte >> 4) & 3);
                out[3] = ((byte << 2) & 0x30) | (byte & 3);
                break;
            case 2:
                out[4] = 0;
                out[5] = 0;
                break;
            case 3:
                out[6] = 0;
                out[7] = 0;
                out += 8;
                break;
            }
        }
        D_80190F4C->value = 1;
    }
    return D_80190F4C->data;
}
