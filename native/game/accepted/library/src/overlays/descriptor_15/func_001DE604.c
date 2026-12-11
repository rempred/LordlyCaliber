#include "game/descriptor_15_image_scene.h"
#include "common/bcopy.h"

u16 func_0004f3c8(s8 *text);
u8 func_0004f2e4(u8 character, s32 alternate);
s32 func_00050620(u8 **cursor);
u8 *func_000507e8(s32 id);
void func_001DE484(SizeCE *image, s32 x, s32 y, u8 *glyph);
void memset_00023780(void *buffer, s32 bytes);
s32 sprintf(char *buffer, const char *format, ...);
s8 *strcpy_0002c950(s8 *destination, s8 *source);
extern char *D_801B8B1C[], *D_801B8A44[];
extern char D_801B8A3C[];

extern const char D_801B9B8C[]; /* "%s Scene %d" */
extern const char D_801B9B98[]; /* "999:59:59" */
extern const char D_801B9BA4[]; /* "%d:%02d:%02d" */

typedef struct {
    u8 kind, number, category, unused;
    u16 value;
    u8 detail[2];
    u8 text[1];
} ImageTextRecord;

static inline s32 next_line(s32 y, s32 spacing)
{
    s32 next_y = y + 14;
    return next_y + spacing;
}

static inline s32 detail_left(u16 width, s32 x, s32 inset)
{
    u32 center = (116 - (s32)width) / 2;
    s32 origin = center + x;
    u32 margin = inset + 6;

    return origin + margin;
}

static inline void load_glyph(s16 code, u32 size, u8 *buffer)
{
    u8 *source;

    if (code >= 0) {
        source = func_000507e8(code);
        if (source != 0) {
            memcpy(source, buffer, size);
            return;
        }
    }
    memset_00023780(buffer, size);
}

#define READ_TEXT_WIDTH(width, line_text) \
    do { \
        (width) = func_0004f3c8((s8 *)(line_text)); \
    } while (0)

#define LOAD_GLYPH(code, size, buffer) \
    do { \
        load_glyph((code), (size), (buffer)); \
    } while (0)

static inline void draw_glyphs(SizeCE *image, u8 *cursor, s32 x, s32 top)
{
    u8 glyph[0x70];
    u8 *buffer;

    if (*cursor) {
        buffer = glyph;
        do {
            u32 advance;
            s16 code;

            advance = (u8)func_0004f2e4(*cursor, 0);
            code = (s16)func_00050620(&cursor);
            LOAD_GLYPH(code, sizeof(glyph), buffer);
            func_001DE484(image, x, top, glyph);
            x += advance;
        } while (*cursor);
    }
}

static inline void draw_missing(s32 x, SizeCE *image, s32 inset, s32 y)
{
    u8 *cursor;
    s32 draw_x, draw_y;
    u16 width;

    do {
        draw_y = y;
    } while (0);
    width = func_0004f3c8((s8 *)D_801B8A3C);
    draw_x = (116 - (s32)width) / 2 + x + inset;
    cursor = (u8 *)D_801B8A3C;
    draw_glyphs(image, cursor, draw_x, draw_y);
}

void func_001DE604(void *source, SizeCE *image, s32 x, s32 y, s32 inset, s32 spacing)
{
    char text[256];
    s32 draw_y, draw_x;
    u8 *line_text;
    u16 width;

    if (source != 0) {
        u8 kind, number;
        u16 value;
        ImageTextRecord *record;

        do {
            line_text = ((ImageTextRecord *)source)->text;
        } while (0);
        READ_TEXT_WIDTH(width, line_text);
        do {
            draw_y = y;
        } while (0);
        draw_x = (116 - (s32)width) / 2 + x + inset;
        draw_glyphs(image, line_text, draw_x, draw_y);

        record = source;
        if (record->category == 0x35) {
            kind = record->kind + 1;
            number = 0;
        } else {
            number = record->number;
            kind = record->kind;
        }
        line_text = (u8 *)D_801B8B1C[kind];
        if (number) {
            sprintf(text, D_801B9B8C, (char *)line_text, number);
        } else {
            strcpy_0002c950((s8 *)text, (s8 *)line_text);
        }
        line_text = (u8 *)text;
        READ_TEXT_WIDTH(width, line_text);
        draw_y = next_line(draw_y, spacing);
        draw_x = (116 - (s32)width) / 2 + x + inset;
        draw_glyphs(image, line_text, draw_x, draw_y);

        line_text = (u8 *)D_801B8A44[record->category];
        width = (u16)func_0004f3c8((s8 *)line_text);
        draw_y = next_line(draw_y, spacing);
        draw_x = (116 - (s32)width) / 2 + x + inset;
        draw_glyphs(image, line_text, draw_x, draw_y);

        value = record->value;
        if (value >= 1000) {
            sprintf(text, D_801B9B98, value);
        } else {
            sprintf(text, D_801B9BA4, value, record->detail[0],
                    record->detail[1]);
        }
        line_text = (u8 *)text;
        width = (u16)func_0004f3c8((s8 *)line_text);
        draw_y = next_line(draw_y, spacing);
        draw_x = detail_left(width, x, inset);
        draw_glyphs(image, line_text, draw_x, draw_y);
    } else {
        draw_missing(x, image, inset, y);
    }
}
