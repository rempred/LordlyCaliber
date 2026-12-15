/*
 * Show the chosen quantity, purchase limit, total price and available Goth.
 * Draw assigned and owned counts for the selected inventory entry and
 * show the quantity cursor while the player edits the order.
 */
#include "game/ovl09_draw.h"
#include "game/cutscene_panels.h"
#include "game/shop_price_interface.h"

typedef struct { u32 w0, w1; } ShopGfx;
typedef struct { s16 field00, field02, field04, field06, field08; } ShopRow;
extern u32 *g_display_list_cursor;
extern ShopRow *D_80219F40;
extern u8 D_8021A121, D_8021A122, D_8021A123, D_80219D24;
extern u32 D_8021A0D8[], D_8021A010[];
extern u16 D_8018E6D2[][6], D_8018C414[][16];
extern u8 D_80193AC2[][4];
extern u8 D_80196B02[];
extern u32 g_player_goth;
extern s32 D_80214F4C;
extern const u16 D_80211558[];
extern u8 D_80213648[], D_80210258[], D_802102B8[];
extern const u16 D_80212318[];
extern const u8 D_80211DD0[];
extern u8 *D_801F36C0, *D_801F0B90, *D_8021A12C;
extern void *D_8021A128;
extern u8 func_0019B21C(u8 category);
extern u8 func_0019B26C(u16 selected, u8 mode);
extern s32 inventory_find_item_index(s32 item);
extern s32 inventory_find_equipment_index(s32 item);
extern u8 item_get_squad_pack_exclusion(s32 item);
extern void func_000523b4(int);
extern void stage_map_load_icon_texture(void *palette, void *image, u16 width, u16 height, u16 mode);
extern void stage_map_draw_icon(s32 x, s32 y, s32 size);
extern void stage_map_load_digit_sheet(void);
extern void stage_map_load_palette_16(u32 pal);
extern void stage_map_set_scissor(s32 x, s32 y, s32 width, s32 height);
extern void panel_draw_selection_cursor(s32 x, s32 y);

#define W32(off) (*(s32 *)((u8 *)window + (off)))
#define ROW() (&D_80219F40[D_8021A121])
#define COMMAND(a,b) { \
    ShopGfx *g = (ShopGfx *)g_display_list_cursor; \
    g_display_list_cursor = (u32 *)(g + 1); \
    g->w0 = (u32)(a); g->w1 = (u32)(b); \
}
#define CLIP4(v) (((u32)(v) << 2) & \
                  (u32)(~(s32)(s16)((u32)(v) << 2) >> 31) & 0xFFC)

void func_0019A294(Panel *window, s32 slot)
{
    s32 x, y, quantity;
    u32 item, price, index;
    u32 slot_word = ((u32)slot << 1) + (u32)window;
    if (*(s16 *)(slot_word + 0x18) == 0) {
        return;
    }
    x = W32(0x2C);
    y = W32(0x30);
    {
        u32 sync = 0xE7000000;
        ShopGfx *g = (ShopGfx *)g_display_list_cursor;
        s32 value;
        g->w0 = sync;
        g->w1 = 0;
        value = *(s16 *)(slot_word + 0x18);
        g_display_list_cursor = (u32 *)(g + 1);
        func_000523b4(value);
    }
    if (D_8021A121 == D_8021A122) {
        item = D_8021A0D8[ROW()->field00];
        price = D_8018E6D2[item][0];
        quantity = func_0019B26C((u16)item, 0);
    } else {
        u32 category = func_0019B21C(D_8021A121);
        item = D_8021A010[ROW()->field00 + category];
        if (item == 250) {
            price = func_0019BD14();
        } else {
            price = D_8018C414[item][0];
        }
        quantity = func_0019B26C((u16)item, 1);
    }
    {
    s32 left, line_y;
    u32 *money;
    COMMAND(0xDE000000, D_80213648);
    stage_map_load_icon_texture((void *)D_80211558, D_8021A128, 80, 17, 2);
    left = x + 28;
    line_y = y + 9;
    stage_map_draw_icon(left, line_y, 25);
    {
        s32 caption_x = x + 13;
        if ((D_8021A123 & 0x80) == 0) {
            caption_x = x + 20;
        }
        stage_map_draw_icon(caption_x, y + 19, 52);
    }
    stage_map_draw_icon(left, y + 39, 25);
    stage_map_load_digit_sheet();
    stage_map_draw_split_row_digits(x + 12, y + 9, quantity ? (D_8021A123 & 0x7F) : 0, 2);
    stage_map_draw_split_row_digits(x + 38, y + 9, quantity, 2);
    money = &g_player_goth;
    stage_map_draw_split_row_digits(x + 74, y + 39, *money, 7);
    if (*money < price) {
        stage_map_load_palette_16((u32)D_802102B8);
    } else {
        stage_map_load_palette_16((u32)D_80210258);
    }
    stage_map_draw_split_row_digits(x + 86, y + 9, price * (D_8021A123 & 0x7F), 5);
    stage_map_load_palette_16((u32)D_80210258);
    }
    if (D_8021A121 == D_8021A122) {
        item &= 0xFFFF;
        /* This cast lets KMC reuse the masked key for the later call. */
        index = (u16)inventory_find_item_index((u16)item);
        if (index == 511) {
            s32 line_y = y + 39;
            stage_map_draw_split_row_digits(x + 12, line_y, 0, 2);
            stage_map_draw_split_row_digits(x + 38, line_y, 0, 2);
        } else {
            if (!item_get_squad_pack_exclusion(item)) {
                stage_map_draw_split_row_digits(x + 12, y + 39, D_80193AC2[index][0], 2);
            }
            stage_map_draw_split_row_digits(x + 38, y + 39, D_80193AC2[index][1], 2);
        }
    } else {
        s32 resource_x;
        item = (u16)inventory_find_equipment_index((u16)item);
        resource_x = x + 12;
        if (item == 511) {
            s32 line_y = y + 39;
            stage_map_draw_split_row_digits(resource_x, line_y, 0, 2);
            stage_map_draw_split_row_digits(x + 38, line_y, 0, 2);
        } else {
            s32 line_y;
            item <<= 2;
            line_y = y + 39;
            stage_map_draw_split_row_digits(resource_x, line_y, D_80196B02[item], 2);
            stage_map_draw_split_row_digits(x + 38, line_y, D_80196B02[item + 1], 2);
        }
    }
    {
    s32 left, line_y;
    s32 mode = 2;
    stage_map_set_scissor(W32(0x2C) - 8, W32(0x30) - 8, window->field34 + 4, W32(0x38) + 4);
    stage_map_load_icon_texture(D_801F36C0 + 0x320, D_801F0B90 + 0x2828, 48, 32, mode);
    line_y = y - 6;
    stage_map_draw_icon(x + 80, line_y, 35);
    stage_map_draw_icon(x + 126, y + 10, 26);
    left = x + 10;
    stage_map_draw_icon(left, line_y, 77);
    stage_map_load_icon_texture(D_8021A12C + 0x220, D_8021A12C + 0xB868, 32, 7, mode);
    stage_map_draw_icon(left, line_y, 120);
    }
    {
    stage_map_load_icon_texture(D_801F36C0 + 0x300, D_801F0B90 + 0x27E8, 16, 8, 4);
    {
        ShopGfx *g = (ShopGfx *)g_display_list_cursor;
        ShopGfx *texture_command;
        u32 texture_word;
        s32 wrapped_x;
        s32 width;
        u32 upper_y, scaled_width;
        g_display_list_cursor = (u32 *)(g + 1);
        g[0].w0 = 0xE7000000;
        g[0].w1 = 0;
        /* This observed member read and the following real wrapped-x producer
         * retain the original scheduling with the matching compiler. */
        width = window->field34;
        wrapped_x = (s16)((u32)x << 2);
        g_display_list_cursor = (u32 *)(g + 2);
        g[1].w1 = (CLIP4(x) << 12) | CLIP4(y + 26);
        scaled_width = (u32)width << 2;
        upper_y = CLIP4(y + 31) | 0xE4000000;
        scaled_width &= (u32)(~(s32)(s16)((u32)width << 2) >> 31);
        scaled_width &= 0xFFC;
        g[1].w0 = (scaled_width << 12) | upper_y;
        texture_command = g + 2;
        g_display_list_cursor = (u32 *)(g + 3);
        texture_command->w0 = 0xE1000000;
        if (wrapped_x < 0) {
            s32 scaled = wrapped_x * 8;
            texture_word = (480 - (scaled & -(scaled < 1))) << 16;
        } else {
            texture_word = 0x01E00000;
        }
        texture_command->w1 = texture_word;
        if ((s32)((u32)(y + 26) << 2) < 0) {
            s32 scaled = (s32)((u32)(y + 26) << 18) >> 13;
            s32 nonpositive = scaled < 1;
            nonpositive = -nonpositive;
            scaled &= nonpositive;
            scaled = -scaled;
            texture_command->w1 = texture_word | (u16)scaled;
        }
    }
    COMMAND(0xF1000000, 0x04000400);
    COMMAND(0xE7000000, 0);
    }
    {
    s32 line_y;
    stage_map_load_icon_texture(D_801F36C0 + 0x320, D_801F0B90 + 0x2828, 48, 32, 2);
    line_y = y + 24;
    stage_map_draw_icon(x + 68, line_y, 30);
    stage_map_draw_icon(x + 92, line_y, 31);
    stage_map_draw_icon(x + 126, y + 40, 26);
    COMMAND(0xDE000000, D_80213648);
    COMMAND(0xE3001201, 0);
    stage_map_load_icon_texture((void *)D_80212318, (void *)D_80211DD0, 48, 56, 2);
    stage_map_draw_icon(x + 10, line_y, 44);
    }
    if (D_80219D24 == 4) {
        s32 counter = D_80214F4C;
        s32 offset = counter < 4 ? counter : 7 - counter;
        stage_map_set_scissor(W32(0x2C) - 16, W32(0x80), window->field34, W32(0x88));
        panel_draw_selection_cursor(x + offset - 11, y + 8);
    }
}





