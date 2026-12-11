#include "game/combat_draw_commands.h"
#include "game/cutscene_panels.h"
#include "game/title_image_header.h"

void func_00290A78(u8 slot) {
    TitleImageHeader *image = *(TitleImageHeader **)(0x214 + ((u32)g_cutscene_panel_position_state + ((u32)slot << 2)));
    u32 palette_offset = (((image->width + 15U) >> 4) << 3) * image->height;
    u8 *pixels = image->pixels;

    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)((u8 *)image + (palette_offset + 8)));
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)pixels);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07014050);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x070FF400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400400, 0x00014050);
    COMBAT_DRAW_PAIR(0xF2000000, 0x0007C07C);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
