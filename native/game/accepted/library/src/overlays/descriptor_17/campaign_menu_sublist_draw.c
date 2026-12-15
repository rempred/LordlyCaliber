/*
 * Draw the visible rows of the campaign submenu and its selection cursor.
 * Offset the cursor by the first visible row and show a scroll indicator
 * when the list extends beyond the panel.
 */
#include "game/ovl_17_menus.h"
#include "game/combat_draw_commands.h"
#include "game/title_image_header.h"

extern s32 *D_8019C8F8;
extern u8 *D_8019C8E0;
extern TitleImageHeader *volatile D_8019C8D4;
extern s8 D_8019C8FC, D_8019C8FD, D_8019C8FE;
extern u16 D_8019C8F6;
void func_000523b4(s32 fade);
void func_0004ef34(void *text, s32 x, s32 y);
void panel_draw_selection_cursor(s32 x, s32 y);

#define EMIT COMBAT_DRAW_PAIR
#define SYNC() EMIT(0xE7000000, 0)
#define WORDS(width, shift) (((u32)(width) + (1u << (shift)) - 1u) >> (shift))
static inline u32 texture_row_pixels(TitleImageHeader *image)
{
    u32 width = image->width;
    if (image->field03 == 3) return WORDS(width, 2) * 4;
    if (image->field03 == 2) return WORDS(width, 2) * 4;
    if (image->field03 == 1) return WORDS(width, 3) * 8;
    return WORDS(width, 4) * 16;
}

static inline u32 texture_row_bytes(TitleImageHeader *image)
{
    u32 width = image->width;
    if (image->field03 == 3) return WORDS(width, 2) * 16;
    if (image->field03 == 2) return WORDS(width, 2) * 8;
    if (image->field03 == 1) return WORDS(width, 3) * 8;
    return WORDS(width, 4) * 8;
}

#define LIMIT_LOAD(value) ((value) < 2047u ? (value) : 2047u)
#define AT_LEAST_ONE(value) ((value) ? (value) : 1u)
#define QUARTER(pixel) ((s32)((u32)(pixel) * 4u))
#define SCREEN(pixel) ((u32)QUARTER(pixel) & (u32)(~(s32)(s16)QUARTER(pixel) >> 31) & 0xFFCu)
#define MIN_OFFSET(pixel) ((s16)QUARTER(pixel) * 8 < 0 ? (s16)QUARTER(pixel) * 8 : 0)

static inline s8 menu_first_row(void)
{
    return D_8019C8FD;
}

void func_00069900(Panel *panel, s32 index)
{
    s32 row, end;
    s16 text_x, text_y;
    TitleImageHeader *image;
    s32 x, y;
    u8 *pixels;
    u8 *palette;

    SYNC();
    func_000523b4(panel->field18);
    text_x = panel->field2C + 20;
    text_y = panel->field30 + 5;
    row = menu_first_row();
    end = menu_first_row() + D_8019C8FE;
    for (; (row < D_8019C8F6) & (row < end); row++) {
        func_0004ef34(D_8019C8E0 + ((s32 *)D_8019C8E0)[D_8019C8F8[row]], text_x, text_y);
        text_y += 20;
    }
    if (panel->field26 != 0) {
        return;
    }
    {
        s32 origin_x = panel->field2C;
        s32 origin_y = panel->field30;
        s32 rows = D_8019C8FC - D_8019C8FD;
        panel_draw_selection_cursor(origin_x, (origin_y + rows * 20) + 6);
    }
    SYNC();
    EMIT(0xED000000, 0x004FC3BC);
    SYNC();
    x = ((volatile Panel *)panel)->field2C + 6;
    y = ((volatile Panel *)panel)->field30 - 3;
    image = D_8019C8D4;
    pixels = image->pixels;
    palette = pixels + texture_row_bytes(image) * image->height;
    SYNC();
    EMIT(0xE3001001, 0x8000);
    EMIT(0xFD100000, (u32)palette);
    EMIT(0xE8000000, 0);
    EMIT(0xF5000100, 0x07000000);
    EMIT(0xE6000000, 0);
    EMIT(0xF0000000, 0x0703C000);
    SYNC();
    EMIT(0xFD500000, (u32)pixels);
    EMIT(0xF5500000, 0x07000000);
    EMIT(0xE6000000, 0);
    EMIT(0xF3000000, 0x07000000 | ((LIMIT_LOAD(texture_row_pixels(image) * 2 - 1) & 0xFFF) << 12) |
         (((2047u + AT_LEAST_ONE(texture_row_pixels(image) >> 4)) / AT_LEAST_ONE(texture_row_pixels(image) >> 4)) & 0xFFF));
    SYNC();
    EMIT(0xF5400000 | (((((texture_row_pixels(image) >> 1) + 7) >> 3) & 0x1FF) << 9), 0);
    EMIT(0xF2000000, ((((texture_row_pixels(image) - 1) * 4) & 0xFFF) << 12) | 0x1C);
    SYNC();
    EMIT(((s16)QUARTER(x + texture_row_pixels(image)) > 0 ?
          (((QUARTER(x + texture_row_pixels(image)) & 0xFFC) << 12) | 0xE4000000) : 0xE4000000) | SCREEN(y + 8),
         (SCREEN(x) << 12) | SCREEN(y));
    EMIT(0xE1000000, ((u32)((s16)QUARTER(x) < 0 ? -MIN_OFFSET(x) : 0) << 16) | (u16)(QUARTER(y) < 0 ? -MIN_OFFSET(y) : 0));
    EMIT(0xF1000000, 0x04000400);
    SYNC();
    {
        s32 count = D_8019C8F0.count;
        if (D_8019C8FE < count) {
            func_000535d0(panel, D_8019C8FD, D_8019C8FE, count - 1,
                      panel->field34 - 5, panel->field30, panel->field38 - 7);
        }
    }
}
