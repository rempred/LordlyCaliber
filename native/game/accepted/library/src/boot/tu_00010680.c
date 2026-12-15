#include "game/rdp_setup_displaylist.h"

#define EMIT_TEXT_COMMAND(first, second)                \
    {                                                   \
        Gfx *packet = (*D_800B17B0)++;                  \
        packet->w0 = (first);                           \
        packet->w1 = (second);                          \
    }

static Gfx **D_800B17B0;
static s16 D_800B17B4;
static s16 D_800B17B6;
static s16 D_800B17B8;
static s16 D_800B17BA;
static s16 D_800B17BC;
static s16 D_800B17BE;
static s16 D_800B17C0;
static u8 D_800B17C2;

extern Gfx D_800A96C8[];
extern u8 D_800A96C0;
extern Gfx D_800A9790[];
extern Gfx D_800A97C8[];
extern Gfx D_800A9810[];

s32 parse_decimal_inline(const u8 **cursor);
u32 char_to_glyph_index(u8 letter);

void set_dl_cursor(int value)
{
    D_800B17B0 = (Gfx **)value;
}

void text_render_begin(void)
{
    Gfx **cursor = D_800B17B0;
    Gfx *command;
    D_800B17B4 = D_800B17B6 = D_800B17B8 = D_800B17BA =
        D_800B17BC = D_800B17BE = D_800B17C0 = 0;
    D_800B17C2 = 0xFF;
    D_800A96C0 = 0;
    command = (*cursor)++;
    command->w0 = 0xDE000000;
    command->w1 = (u32)D_800A96C8;
}

void text_render_begin_at(s16 x, s16 y)
{
    Gfx **cursor = D_800B17B0;
    Gfx *command;
    D_800B17B4 = D_800B17B6 = D_800B17B8 = D_800B17BA =
        D_800B17BC = D_800B17BE = D_800B17C0 = 0;
    D_800B17C2 = 0xFF;
    D_800A96C0 = 0;
    command = (*cursor)++;
    command->w0 = 0xDE000000;
    command->w1 = (u32)D_800A96C8;
    D_800B17B4 = x;
    D_800B17B6 = y;
}

static void func_0001078C(void)
{
    Gfx *command = (*D_800B17B0)++;
    command->w0 = 0xDE000000;
    command->w1 = (u32)D_800A9790;
}

static inline void emit_glyph_origin(s32 tile)
{
    EMIT_TEXT_COMMAND(0xE1000000, ((tile & 7u) << 24) | ((tile * 32u) & 0xFF00));
}

static inline void render_letter(u8 letter)
{
    u16 glyph;
    u32 bank;
    s32 x, y;
    Gfx *command;

    glyph = char_to_glyph_index(letter);
    bank = (glyph >> 6) & 1;
    if (bank != D_800B17C2) {
        D_800B17C2 = bank;
        if ((u8)bank) {
            EMIT_TEXT_COMMAND(0xDE000000, (u32)D_800A9810);
        } else {
            EMIT_TEXT_COMMAND(0xDE000000, (u32)D_800A97C8);
        }
        D_800B17BE = ~D_800B17C0;
    }
    glyph &= 0x3F;
    if ((u16)D_800B17BE != (u16)D_800B17C0) {
        D_800B17BE = D_800B17C0;
        EMIT_TEXT_COMMAND(0xE7000000, 0);
        EMIT_TEXT_COMMAND(0xF5400800, (D_800B17C0 & 15) << 20);
        EMIT_TEXT_COMMAND(0xE7000000, 0);
    }
    EMIT_TEXT_COMMAND(0xE7000000, 0);

    {
        u32 left, right, top, bottom;

        command = (*D_800B17B0)++;
        x = D_800B17B4;
        x += D_800B17BA;
        left = ((u32)x * 4 & 4095) << 12;
        right = ((u32)(x + 8) * 4 & 4095) << 12;
        y = D_800B17B6 + D_800B17BC;
        bottom = (u32)(y + 8) * 4 & 4095;
        top = (u32)y * 4 & 4095;
        command->w0 = (0xE4000000u | right) | bottom;
        command->w1 = left | top;
    }
    emit_glyph_origin((s32)glyph);
    EMIT_TEXT_COMMAND(0xF1000000, 0x04000400);
    EMIT_TEXT_COMMAND(0xE7000000, 0);
    EMIT_TEXT_COMMAND(0xE7000000, 0);
}

static void text_draw_string(const u8 *text)
{
    u8 letter;

    EMIT_TEXT_COMMAND(0xE7000000, 0);
    /* KMC schedules this first byte load after the sync packet stores. */
    for (letter = *(u8 *)text++; letter; letter = *text++) {
        if (!D_800A96C0) {
            if (letter == '\t') {
                D_800B17BA = (D_800B17BA / 8 + 4) / 4 * 32;
                continue;
            }
            if (letter == '\n') {
                D_800B17BA = D_800B17B8;
                D_800B17BC += 9;
                continue;
            }
            if (letter == '{') {
                letter = *text++;
                switch (letter) {
                case 'C':
                case 'c':
                    D_800B17C0 = parse_decimal_inline(&text);
                    break;
                }
                continue;
            }
        }
        if (letter != ' ') {
            render_letter(letter);
        }
        D_800B17BA += 8;
    }
}

void text_draw_string_xy(const u8 *text, s32 x, s32 y)
{
    D_800B17B8 = x;
    D_800B17BA = x;
    D_800B17BC = y;
    text_draw_string(text);
}

void text_draw_string_flagged(const u8 *text, s32 x, s32 y)
{
    D_800B17B8 = x;
    D_800B17BA = x;
    D_800B17BC = y;
    D_800A96C0 = 1;
    text_draw_string(text);
    D_800A96C0 = 0;
}
