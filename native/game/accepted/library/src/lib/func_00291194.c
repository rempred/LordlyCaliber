#include "game/cutscene_panels.h"
#include "game/chapter_card.h"
#include "game/scenario_panel_rect.h"

#define PIPE_SYNC() COMBAT_DRAW_PAIR(0xE7000000, 0)
#define LOAD_PALETTE(address) { \
    COMBAT_DRAW_PAIR(0xFD100000, (u32)(address)); \
    COMBAT_DRAW_PAIR(0xE8000000, 0); \
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000); \
    PIPE_SYNC(); \
}

#define IMAGE_WIDTH(img) func_0028acdc((img)->field03, (img)->width)
#define WIDTH_WORDS(img) (IMAGE_WIDTH(img) / 16U)
#define STRIP_LAST_TEXEL(img) (((IMAGE_WIDTH(img) * 8) >> 2) - 1)

void func_00291194(u8 mode, Panel *panel) {
    s32 id = mode;
    PanelParameters *params;
    TitleImageHeader *image;
    u8 *pixels;
    u8 *palette = 0;
    s32 x, y;
    s32 line, bytes;

    PIPE_SYNC();
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    params = g_cutscene_panel_params;
    if ((u32)id >= 3) {
        image = params->field0C;
        bytes = func_0028ac88(image->field03, image->width);
        line = (id - 3) * 8;
        pixels = image->pixels;
        pixels += bytes * line;
        palette = (u8 *)g_cutscene_panel_params->field0C +
                  (func_0028ac88(image->field03, image->width) * image->height + 8);
    } else {
        image = params->field08;
        bytes = func_0028ac88(image->field03, image->width);
        line = id * 8;
        pixels = image->pixels;
        pixels += bytes * line;
    }

    if (mode == 4) {
        x = panel->field2C + 50;
    } else {
        x = panel->field2C + 6;
    }
    if (mode != 1) {
        y = panel->field30 - 3;
    } else {
        y = panel->field30 - 5;
    }

    PIPE_SYNC();
    COMBAT_DRAW_PAIR(0xED000000, 0x4FC3BC);
    PIPE_SYNC();
    PIPE_SYNC();
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    if (mode >= 3) {
        LOAD_PALETTE(palette);
    } else {
        LOAD_PALETTE(g_cutscene_panel_params->field04);
    }

    COMBAT_DRAW_PAIR(0xFD500000, (u32)pixels);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    {
        CombatDrawCommand *command = g_display_list_cursor++;
        u32 numerator;
        u32 tile_bits;
        u32 load_word;

        command->first = 0xF3000000;
        numerator = WIDTH_WORDS(image) ? WIDTH_WORDS(image) + 2047 : 2048;
        tile_bits = STRIP_LAST_TEXEL(image) < 2047
            ? 0x07000000 | COMBAT_DRAW_FIELD(STRIP_LAST_TEXEL(image), 12, 12)
            : 0x077FF000;
        if (WIDTH_WORDS(image)) {
            load_word = tile_bits | COMBAT_DRAW_FIELD(numerator / WIDTH_WORDS(image), 0, 12);
        } else {
            load_word = tile_bits | COMBAT_DRAW_FIELD(numerator, 0, 12);
        }
        command->second = load_word;
    }
    PIPE_SYNC();
    COMBAT_DRAW_PAIR(0xF5400000 | COMBAT_DRAW_FIELD(((IMAGE_WIDTH(image) >> 1) + 7) >> 3, 9, 9), 0);
    COMBAT_DRAW_PAIR(0xF2000000, COMBAT_DRAW_FIELD((IMAGE_WIDTH(image) - 1) * 4, 12, 12) | 28);
    PANEL_RECT(x, y, x + IMAGE_WIDTH(image), y + 8, 0, 0);
    PIPE_SYNC();
}

