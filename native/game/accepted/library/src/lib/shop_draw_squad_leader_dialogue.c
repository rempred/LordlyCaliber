/*
 * Draw the squad pack and leader panels for the shop. The dialogue
 * selectors index a pool of zero-terminated lines. The equipment
 * panel uses the two adjacent groups of bonus callbacks.
 */
#include "game/ovl09_draw.h"
#include "game/cutscene_panels.h"
#include "game/equipment_data.h"
#include "game/character_record.h"
#include "game/shop_panel_tables.h"

typedef struct { u32 w0, w1; } ShopGfx;

extern u8 D_80219790[];
u8 *D_80219C5C[50] = {
    D_80219790 + 0x000, D_80219790 + 0x020, D_80219790 + 0x034, D_80219790 + 0x04C,
    D_80219790 + 0x050, D_80219790 + 0x064, D_80219790 + 0x068, D_80219790 + 0x080,
    D_80219790 + 0x084, D_80219790 + 0x0A0, D_80219790 + 0x0A4, D_80219790 + 0x0C0,
    D_80219790 + 0x0C4, D_80219790 + 0x0E0, D_80219790 + 0x0E4, D_80219790 + 0x104,
    D_80219790 + 0x114, D_80219790 + 0x130, D_80219790 + 0x134, D_80219790 + 0x154,
    D_80219790 + 0x160, D_80219790 + 0x180, D_80219790 + 0x198, D_80219790 + 0x1B8,
    D_80219790 + 0x1D0, D_80219790 + 0x1F0, D_80219790 + 0x1F4, D_80219790 + 0x218,
    D_80219790 + 0x228, D_80219790 + 0x24C, D_80219790 + 0x25C, D_80219790 + 0x280,
    D_80219790 + 0x294, D_80219790 + 0x2B0, D_80219790 + 0x2CC, D_80219790 + 0x2E8,
    D_80219790 + 0x2F8, D_80219790 + 0x318, D_80219790 + 0x32C, D_80219790 + 0x344,
    D_80219790 + 0x348, D_80219790 + 0x364, D_80219790 + 0x374, D_80219790 + 0x394,
    D_80219790 + 0x3B4, D_80219790 + 0x3D4, D_80219790 + 0x3FC, D_80219790 + 0x41C,
    D_80219790 + 0x428, D_80219790 + 0x44C,
};

u8 D_80219D24 = 0;
u8 D_80219D25 = 0;
u8 D_80219D26 = 0x90;
static u8 s_shopPadding = 0;

ShopStatBonus D_80219D28[6] = {
    equipment_get_strength_bonus, equipment_get_vitality_bonus,
    equipment_get_intelligence_bonus, equipment_get_mentality_bonus,
    equipment_get_agility_bonus, equipment_get_dexterity_bonus,
};
ShopResistanceBonus D_80219D40[7] = {
    equipment_get_physical_resistance_bonus,
    equipment_get_air_resistance_bonus,
    equipment_get_fire_resistance_bonus,
    equipment_get_earth_resistance_bonus,
    equipment_get_water_resistance_bonus,
    equipment_get_virtue_resistance_bonus,
    equipment_get_bane_resistance_bonus,
};
static u32 s_bonusPadding = 0;

extern u32 *g_display_list_cursor;
extern const u16 D_80211558[];
extern u8 D_80213648[], D_80219C14[];
extern void *D_8021A128;
extern u8 D_8021A124;
extern void func_000523b4(int);
extern void stage_map_load_icon_texture(void *palette, void *image, u16 width, u16 height, u16 mode);
extern void stage_map_draw_icon(s32 x, s32 y, s32 size);
extern void func_0004ef34(void *text, s32 x, s32 y);

extern u16 *D_8021A134;
extern void *D_8021A130;
extern s32 D_801F3658;
extern u8 D_801971F2[][25];
extern u8 D_80219DB8[], D_80219C28[][2];
extern void stage_map_load_palette_256(u32 pal);
extern void stage_map_draw_panel_border(s32 x0, s32 y0, s32 x1, s32 y1);
extern void bzero(void *, int);
extern int sprintf(char *buffer, const char *format, ...);

#define COMMAND(a,b) { \
    ShopGfx *g = (ShopGfx *)g_display_list_cursor; \
    g_display_list_cursor = (u32 *)(g + 1); \
    g->w0 = (u32)(a); g->w1 = (u32)(b); \
}

void func_0019AA04(Panel *window, s32 slot)
{
    s32 x, y, line_y;
    s32 value;
    ShopGfx *command;
    u32 sync;
    u32 slot_word = ((u32)slot << 1) + (u32)window;
    if (*(s16 *)(slot_word + 0x18) == 0) {
        return;
    }
    x = window->field2C;
    y = window->field30;
    /* Keep opcode initialization within the consumed visible-slot path. */
    sync = 0xE7000000;
    command = (ShopGfx *)g_display_list_cursor;
    command->w0 = sync;
    command->w1 = 0;
    value = *(s16 *)(slot_word + 0x18);
    g_display_list_cursor = (u32 *)(command + 1);
    line_y = y + 7;
    func_000523b4(value);

    {
        ShopGfx *display_command = (ShopGfx *)g_display_list_cursor;
        g_display_list_cursor = (u32 *)(display_command + 1);
        display_command->w0 = 0xDE000000;
        display_command->w1 = (u32)D_80213648;
    }
    stage_map_load_icon_texture((void *)D_80211558, D_8021A128, 80, 17, 2);
    stage_map_draw_icon(x + 90, line_y, 25);
    stage_map_draw_icon(x + ((D_8021A124 & 0x80) ? 75 : 82), y + 17, 52);
    stage_map_draw_magnitude_digits(x + 74, line_y, D_8021A124 & 0x7F, 2);
    stage_map_draw_magnitude_digits(x + 100, line_y, (s8)window->field22, 2);
    func_0004ef34(D_80219C14, x + 8, y + 4);
}

void func_0019AB44(Panel *window, s32 slot)
{
    s32 x, y, inner_x, inner_y;
    s32 count, start, index, line_y;
    u32 sync;
    /* Stack capacity reconstructed from the complete framed owner; the
     * observed initialization call consumes 33 bytes. */
    char buffer[50];
    u32 slot_word = ((u32)slot << 1) + (u32)window;
    if (*(s16 *)(slot_word + 0x18) == 0) {
        return;
    }
    x = window->field2C;
    y = window->field30;
    /* Capture this opcode only after the coordinate reads. The pinned
     * compiler then preserves the retail saved-register and load order. */
    sync = 0xE7000000;
    {
        ShopGfx *g = (ShopGfx *)g_display_list_cursor;
        s32 value;
        g->w0 = sync;
        g->w1 = 0;
        value = *(s16 *)(slot_word + 0x18);
        g_display_list_cursor = (u32 *)(g + 1);
        inner_x = x + 6;
        func_000523b4(value);
    }
    COMMAND(0xE3001001, 0x8000);
    stage_map_load_palette_256((u32)D_8021A134);
    inner_y = y + 6;
    COMMAND(0xD7000002, (0x8000u << 16) | 0x8000u);
    COMMAND(0xFD500000, D_8021A130);
    COMMAND(0xF5500000, 0x07000000);
    COMMAND(0xE6000000, 0);
    COMMAND(0xF3000000, 0x073BF19A);
    COMMAND(sync, 0);
    COMMAND(0xF5480A00, 0);
    COMMAND(0xF2000000, 0x0009C0BC);
    stage_map_draw_icon(inner_x, inner_y, 28);
    stage_map_draw_panel_border(inner_x, inner_y, x + 46, y + 54);
    bzero(buffer, 33);
    sprintf(buffer, (const char *)D_80219DB8,
                 (const char *)g_player_character_records[D_801971F2[D_801F3658][0]].record.name);
    func_0004ef34(buffer, x + 52, inner_y);
    count = D_80219C28[(s8)window->field22][1];
    start = D_80219C28[(s8)window->field22][0];
    index = 0;
    if (count != 0) {
        /* Retain the stable table base before initializing the line offset. */
        u8 **texts = D_80219C5C;
        line_y = 22;
        do {
            func_0004ef34(texts[start + index], x + 52, y + line_y);
            line_y += 16;
            index++;
        } while (index < count);
    }
}
