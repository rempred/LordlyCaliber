/*
 * Draw a 16 by 16 shop icon from the shared item sheet or the cached
 * equipment image for the requested stock slot.
 */
#include "common/types.h"

/* Each display-list command is two consecutive words. */
typedef struct { u32 w0; u32 w1; } ShopGfx;

extern u8 D_8021A121, D_8021A122;
extern void *D_80219F48[50];
extern u8 *D_801F3614;
/* Retail publishes the write head after every eight-byte command. */
extern u32 * volatile g_display_list_cursor;
extern void stage_map_load_palette_256(u32 palette);
extern void stage_map_draw_icon(s32 x, s32 y, s32 size);

void func_0019AF78(s32 x, s32 y, s32 item, u32 slot)
{
    u32 first = D_8021A121;
    u32 second = D_8021A122;
    s32 index = item - 1;

    if (first == second) {
        ShopGfx *commands;
        u8 *texture;
        u32 load_block, tile, tile_size;
        stage_map_load_palette_256((u32)D_801F3614);
        load_block = 0x0707F400;
        tile = 0xF5480400;
        commands = (ShopGfx *)g_display_list_cursor;
        tile_size = 0x0003C03C;
        texture = D_801F3614 + 0x200 + ((index & 0xFFFF) << 8);
        g_display_list_cursor = (u32 *)(commands + 1);
        commands[0].w0 = 0xFD500000;
        commands[0].w1 = (u32)texture;
        g_display_list_cursor = (u32 *)(commands + 2);
        commands[1].w0 = 0xF5500000;
        commands[1].w1 = 0x07000000;
        g_display_list_cursor = (u32 *)(commands + 3);
        commands[2].w0 = 0xE6000000;
        commands[2].w1 = 0;
        g_display_list_cursor = (u32 *)(commands + 4);
        commands[3].w0 = 0xF3000000;
        commands[3].w1 = load_block;
        g_display_list_cursor = (u32 *)(commands + 5);
        commands[4].w0 = 0xE7000000;
        commands[4].w1 = 0;
        g_display_list_cursor = (u32 *)(commands + 6);
        commands[5].w0 = tile;
        commands[5].w1 = 0;
        g_display_list_cursor = (u32 *)(commands + 7);
        commands[6].w0 = 0xF2000000;
        commands[6].w1 = tile_size;
    } else {
        ShopGfx *commands;
        u8 *texture;
        u32 load_block, tile, tile_size;
        u32 offset = slot & 0xFF;
        void **base = D_80219F48;
        void **resource = (void **)((u8 *)base + (offset << 2));
        stage_map_load_palette_256((u32)*resource);
        load_block = 0x0707F400;
        tile = 0xF5480400;
        commands = (ShopGfx *)g_display_list_cursor;
        tile_size = 0x0003C03C;
        commands[0].w0 = 0xFD500000;
        texture = (u8 *)*resource;
        g_display_list_cursor = (u32 *)(commands + 1);
        g_display_list_cursor = (u32 *)(commands + 2);
        commands[1].w0 = 0xF5500000;
        commands[1].w1 = 0x07000000;
        g_display_list_cursor = (u32 *)(commands + 3);
        commands[2].w0 = 0xE6000000;
        commands[2].w1 = 0;
        g_display_list_cursor = (u32 *)(commands + 4);
        commands[3].w0 = 0xF3000000;
        commands[3].w1 = load_block;
        g_display_list_cursor = (u32 *)(commands + 5);
        commands[4].w0 = 0xE7000000;
        commands[4].w1 = 0;
        g_display_list_cursor = (u32 *)(commands + 6);
        commands[5].w0 = tile;
        commands[5].w1 = 0;
        g_display_list_cursor = (u32 *)(commands + 7);
        commands[6].w0 = 0xF2000000;
        commands[6].w1 = tile_size;
        commands[0].w1 = (u32)(texture + 0x200);
    }
    stage_map_draw_icon(x, y, 27);
}
