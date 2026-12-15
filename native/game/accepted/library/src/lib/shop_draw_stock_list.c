/*
 * Draw the shop's category tabs, visible stock rows, icons and prices.
 * Highlight the selected row and position the cursor and scroll indicator.
 */
#include "game/ovl09_draw.h"
#include "game/rect_0015f964.h"
#include "game/cutscene_panels.h"
#include "game/indexed_record_lookup.h"
#include "game/shop_price_interface.h"

typedef struct { u32 w0; u32 w1; } ShopGfx;
/* The ten-byte row stores halfwords that the drawing code reads as signed. */
typedef struct {
    u16 field00, field02, field04, field06, field08;
} ShopRow;

/* The display list uses the low byte of the signed panel alpha. */
typedef union {
    s16 value;
    struct { u8 high, low; } bytes;
} ShopAlpha;

typedef struct {
    s32 left, top, right, bottom;
} ShopRect;

typedef struct {
    u8 pad_00[0x18];
    ShopAlpha alpha[2];
} ShopFade;

typedef struct {
    ShopFade fade;
    u8 pad_1C[0x0C];
    u16 mode;
    u8 pad_2A[2];
    ShopRect rect;
    u8 pad_3C[0x40];
    ShopRect scissor;
} ShopWindow;

extern u32 *volatile g_display_list_cursor;
extern ShopRow *D_80219F40;
extern u8 D_8021A121, D_8021A122;
extern u8 D_80219D24, D_80219D25, D_80219D26;
extern s32 D_80214F4C;
extern u32 D_8021A0D8[], D_8021A010[];
extern s8 D_8021A11A[];
extern u16 D_8018E6D2[][6], D_8018C414[][16];
extern void *D_8021A128;
extern u8 *D_801F36C0, *D_801F0B90;
extern u8 D_80210AA8[], D_80210A20[], D_80213648[], D_80210258[];
extern const u16 D_80211530[], D_80211558[], D_80211578[], D_80211BC8[];
extern const u8 D_802115A0[], D_80211DD0[];
extern const u16 D_80212318[];

extern u8 func_0019B21C(u8 category);
extern void func_0019AF78(s32 x, s32 y, s32 item, u32 slot);
extern void func_000523b4(int);
extern void stage_map_set_scissor(s32 a, s32 b, s32 c, s32 d);
extern void stage_map_load_icon_texture(void *palette, void *image, u16 width, u16 height, u16 mode);
extern void stage_map_draw_icon(s32 x, s32 y, s32 size);
extern void stage_map_load_palette_16(u32 pal);
extern void stage_map_load_palette_256(u32 pal);
extern void stage_map_set_draw_alpha(s32 value);
extern void func_00050604(void);
extern void func_00050614(void);
extern signed char *equipment_get_name(s32 item);
extern void func_0004ef34(void *text, s32 x, s32 y);
extern void panel_draw_selection_cursor(s32 x, s32 y);

#define COMMAND(a, b) { \
    ShopGfx *g = (ShopGfx *)g_display_list_cursor; \
    g_display_list_cursor = (u32 *)(g + 1); \
    g->w0 = (u32)(a); g->w1 = (u32)(b); \
}
/* Preserve the original signed-halfword clipping masks. */
#define CLIP4(v) (((u32)(v) << 2) & \
                  (u32)(~(s32)(s16)((u32)(v) << 2) >> 31) & 0xFFC)

void func_001989C4(Panel *panel, s32 slot)
{
    ShopWindow *window = (ShopWindow *)panel;
    s32 y_base, row_count, row, vertical, x, y, item_index;
    ShopRow *info;
    s32 counter, pulse;
    u32 setup_mode;

    if ((window->fade.alpha + slot)->value == 0) {
        return;
    }

    counter = D_80214F4C + 1;
    D_80214F4C = counter;
    D_80214F4C = counter % 8;
    pulse = D_80219D25;
    if ((pulse & 0x7F) >= 31) {
        D_80219D25 = (D_80219D25 & 0x80) ^ 0x80;
    }
    D_80219D25++;
    if (D_80219D25 & 0x80) {
        D_80219D26 += 2;
    } else {
        D_80219D26 -= 2;
    }
    y_base = window->rect.top;
    {
        ShopGfx *g = (ShopGfx *)g_display_list_cursor;
        g->w0 = 0xE7000000;
        g->w1 = 0;
        setup_mode = window->mode;
        g_display_list_cursor = (u32 *)(g + 1);
    }
    if (setup_mode != 3) {
        func_000523b4((window->fade.alpha + slot)->value);
    } else {
        stage_map_set_scissor(window->scissor.left, window->scissor.top,
                              window->scissor.right, window->scissor.bottom);
    }

    /* Keep the scaled index first in the three row pointer assignments for KMC. */
    row_count = (u8)D_80219F40[D_8021A121].field04;
    row = 0;
    if (row < row_count) {
        vertical = 0;
        for (; row < row_count; vertical += 16, row++) {
            u32 item;
            void *text;
            s32 offset;
            s32 field02_word, field08_word, field06_word, field00_word;
            info = (ShopRow *)((u32)D_8021A121 * sizeof(ShopRow) + (u32)D_80219F40);
            y = y_base + row * 16;
            x = window->rect.left;
            /* Keep the real storage reads and signed word consumers separate.
             * The pinned loop pass sees these conversions before they fold to LH;
             * their lifetimes keep the slot-address calculation at its consumer. */
            field02_word = info->field02;
            field02_word = (s16)field02_word;
            item_index = row + field02_word;
            field08_word = info->field08;
            field08_word = (s16)field08_word;
            if (field08_word == item_index) {
                x += 4;
            }
            field06_word = info->field06;
            field06_word = (s16)field06_word;
            if (field06_word < item_index) {
                continue;
            }
            COMMAND(0xDE000000, D_80213648);
            stage_map_load_icon_texture(D_80210AA8, D_80210A20, 16, 16, 2);
            stage_map_draw_icon(x + 4, y + 21, 19);
            COMMAND(0xDE000000, D_80213648);
            stage_map_load_palette_16((u32)D_80210258);
            {
                /* Capture the head before materializing the consumed sync word.
                 * The explicit row consumers retain the neighboring local lifetimes. */
                u32 sync_opcode;
                ShopGfx *g = (ShopGfx *)g_display_list_cursor;
                sync_opcode = 0xE7000000;
                g_display_list_cursor = (u32 *)(g + 1);
                g->w0 = sync_opcode;
                g->w1 = 0;
            }
            field00_word = D_80219F40[D_8021A121].field00;
            field00_word = (s16)field00_word;
            if (field00_word == item_index && D_80219D24 >= 3) {
                stage_map_draw_selection_highlight(window->rect.left, window->rect.right,
                                                   y + 20, y + 36, D_80219D26);
                if (window->mode != 3) {
                    stage_map_set_draw_alpha((window->fade.alpha + slot)->value);
                }
                func_00050604();
                stage_map_load_palette_16((u32)D_80211530);
            }
            if (D_8021A121 == D_8021A122) {
                item = (u16)D_8021A0D8[item_index];
                text = item_get_name(item);
            } else {
                item = (u16)D_8021A010[item_index + func_0019B21C(D_8021A121)];
                text = equipment_get_name(item);
            }
            func_0004ef34(text, x + 20, y + 21);
            func_00050614();
            item &= 0xFFFF;
            if (item != 0) {
                COMMAND(0xE3001001, 0x8000);
                func_0019AF78(x + 4, y + 20, item,
                             (u8)(func_0019B21C(D_8021A121) + item_index));
            }
            if (((s16)D_80219F40[D_8021A121].field00) != item_index) {
                continue;
            }
            if (D_80219D24 == 0 || D_80219D24 == 3 || D_80219D24 == 14) {
                offset = 0;
                if (D_80219D24 == 3) {
                    s32 blink = D_80214F4C;
                    if (blink < 4) {
                        offset = blink;
                    } else {
                        offset = 7 - blink;
                    }
                }
                stage_map_set_scissor(window->rect.left - 16, window->scissor.top,
                                      window->rect.right, window->scissor.bottom);
                panel_draw_selection_cursor(x + offset - 12, vertical + y_base + 23);
            }
        }
    }
    COMMAND(0xDE000000, D_80213648);
    stage_map_load_icon_texture((void *)D_80211558, D_8021A128, 80, 17, 2);
    {
        s32 price_y;
        u32 *equipment_items, *consumable_items;
        row = 0;
        if (row < row_count) {
            equipment_items = D_8021A0D8;
            consumable_items = D_8021A010;
            price_y = y_base;
            for (; row < row_count; row++, price_y += 16) {
                u32 value, item;
                ShopRow *price_info;
                price_info = (ShopRow *)((u32)D_8021A121 * sizeof(ShopRow) + (u32)D_80219F40);
                x = window->rect.left;
                item_index = row + ((s16)price_info->field02);
                if (((s16)price_info->field08) == item_index) {
                    x += 4;
                }
                if (((s16)price_info->field06) < item_index) {
                    continue;
                }
                if ((((s16)price_info->field00) == item_index ||
                     ((s16)price_info->field08) == item_index) && D_80219D24 >= 3) {
                    stage_map_load_palette_16((u32)D_80211578);
                } else {
                    stage_map_load_palette_16((u32)D_80211558);
                }
                if (D_8021A121 == D_8021A122) {
                    item = equipment_items[item_index];
                    value = D_8018E6D2[item][0];
                } else {
                    item = consumable_items[item_index + func_0019B21C(D_8021A121)];
                    if (item == 250) {
                        value = func_0019BD14();
                    } else {
                        value = D_8018C414[item][0];
                    }
                }
                stage_map_draw_magnitude_digits(x + 111, price_y + 25, value, -5);
            }
        }
    }
    x = window->rect.left;
    COMMAND(0xDE000000, D_80213648);
    stage_map_load_palette_256((u32)D_80211BC8);
    row = 0;
    {
        u32 load_block = 0x0730F093;
        u32 tile = 0xF5481C00;
        ShopGfx *commands = (ShopGfx *)g_display_list_cursor;
        u32 size = 0x001BC034;
        s32 last = D_8021A122;
        g_display_list_cursor = (u32 *)(commands + 1);
        commands[0].w0 = 0xFD500000;
        commands[0].w1 = (u32)D_802115A0;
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
        commands[6].w1 = size;
        if (row <= last) {
            u32 clip_sync = 0xE7000000;
            s32 clip_limit, wrapped_y;
            u32 upper_y, scaled_y;
            ShopFade *slot_fade;
            /* The row index is dead after the price pass; reuse its value
             * slot for the selected category during command generation. */
            item_index = D_8021A121;
            /* Fold the alpha byte offset into the load from the slot base in KMC. */
            slot_fade = (ShopFade *)((u32)slot * sizeof(ShopAlpha) + (u32)window);
            upper_y = CLIP4(y_base + 19) | 0xE4000000;
            do {
                u32 lower_y = CLIP4(y_base + 5);
                ShopGfx *g = (ShopGfx *)g_display_list_cursor;
                ShopGfx *texture_command;
                u32 shade = ((0u - ((u32)item_index == (u32)row)) & 0xFF) | 0x60;
                s32 step = row * 15 + 4;
                s32 left = x + step;
                s32 wrapped_x = (s16)((u32)left << 2);
                u32 texture_word;
                wrapped_y = (s16)((u32)(y_base + 5) << 2);
                scaled_y = (u32)wrapped_y << 10;
                clip_limit = last;
                g_display_list_cursor = (u32 *)(g + 1);
                g[0].w0 = 0xFA000000;
                g[0].w1 = (shade << 24) | (shade << 16) | (shade << 8) |
                          slot_fade->alpha[0].bytes.low;
                g_display_list_cursor = (u32 *)(g + 2);
                g[1].w0 = clip_sync;
                g[1].w1 = 0;
                g_display_list_cursor = (u32 *)(g + 3);
                g[2].w0 = (CLIP4(left + 14) << 12) | upper_y;
                g[2].w1 = (CLIP4(left) << 12) | lower_y;
                texture_command = g + 3;
                g_display_list_cursor = (u32 *)(g + 4);
                texture_command->w0 = 0xE1000000;
                texture_word = (u32)(s32)D_8021A11A[row] << 9;
                if (wrapped_x < 0) {
                    s32 scaled = wrapped_x * 8;
                    texture_word = (texture_word - (scaled & -(scaled < 1))) << 16;
                } else {
                    texture_word = (u32)(u16)texture_word << 16;
                }
                texture_command->w1 = texture_word;
                if ((s32)((u32)(y_base + 5) << 2) < 0) {
                    s32 scaled = (s32)scaled_y >> 7;
                    s32 nonpositive = scaled < 1;
                    /* Keep these genuine value updates: the pinned loop pass
                     * otherwise hoists and folds the conditional correction. */
                    nonpositive = -nonpositive;
                    scaled &= nonpositive;
                    scaled = -scaled;
                    texture_command->w1 = texture_word | (u16)scaled;
                }
                {
                    ShopGfx *tail = (ShopGfx *)g_display_list_cursor;
                    g_display_list_cursor = (u32 *)(tail + 1);
                    tail[0].w0 = 0xF1000000;
                    tail[0].w1 = 0x04000400;
                    g_display_list_cursor = (u32 *)(tail + 2);
                    tail[1].w0 = clip_sync;
                    tail[1].w1 = 0;
                }
                row++;
            } while (row <= clip_limit);
        }
    }
    COMMAND(0xFA000000, 0xFFFFFF00 | (window->fade.alpha + slot)->bytes.low);
    stage_map_set_scissor(window->rect.left, window->rect.top - 8,
                          window->rect.right + 8, window->rect.bottom);
    {
        u32 mode_word = 0xE3001201;
        ShopGfx *tail = (ShopGfx *)g_display_list_cursor;
        g_display_list_cursor = (u32 *)(tail + 1);
        tail[0].w0 = 0xDE000000;
        tail[0].w1 = (u32)D_80213648;
        g_display_list_cursor = (u32 *)(tail + 2);
        tail[1].w0 = mode_word;
        tail[1].w1 = 0;
    }
    stage_map_load_icon_texture((void *)D_80212318, (void *)D_80211DD0, 48, 56, 2);
    stage_map_draw_icon(x + 32, y_base - 3, 42);
    stage_map_load_icon_texture(D_801F36C0 + 0x320, D_801F0B90 + 0x2828, 48, 32, 2);
    stage_map_draw_icon(x + 115, y_base - 3, 35);
    if (D_80219D24 == 3) {
        info = (ShopRow *)((u32)D_8021A121 * sizeof(ShopRow) + (u32)D_80219F40);
        if (((s16)info->field04) <= ((s16)info->field06)) {
            func_000535d0(window, (u8)info->field02, ((s16)info->field04) & 0xFF,
                          ((s16)info->field06) & 0xFF, window->rect.right - 4,
                          window->rect.top + 24, window->rect.bottom - 12);
        }
    }
}
