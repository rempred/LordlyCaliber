#include "game/army_org_draw_calls.h"
#include "game/army_org_panel_draw.h"

extern s32 func_00043e18(s32 primary_class, s32 alternate_class);
extern u8 class_get_unit_size(s32 primary_class, s32 alternate_class);
extern u8 class_get_leadership(s32 primary_class, s32 alternate_class);
extern u8 D_8018ECE4[][6];
extern void func_00087dec(void *palette, void *image, u16 width, u16 height);

typedef struct {
    u8 reserved_00[0x14];
    u8 *icon;
    u8 reserved_18[8];
    u8 *large;
    u8 *small;
    u8 *alternate;
    u8 reserved_2C[0x34];
    u8 *background;
} SpritePanelImages;
#define SPRITE_IMAGES ((SpritePanelImages *)g_army_org_workspace)

static inline void draw_large_sprite_image(u8 sprite)
{
    u8 *address;
    CombatDrawCommand *base = g_display_list_cursor;
    CombatDrawCommand *mode = base;
    CombatDrawCommand *sync = base + 1;

    g_display_list_cursor = base + 1;
    mode->first = 0xE3001001;
    g_display_list_cursor = base + 2;
    mode->second = 0x8000;
    sync->first = 0xE7000000;
    sync->second = 0;
    address = SPRITE_IMAGES->large;
    func_00087dec(address + 0x200, address + (sprite * 0x380 + 0x400), 32, 28);
}

static inline void load_sprite_background(void)
{
    CombatDrawCommand *base = g_display_list_cursor;
    CombatDrawCommand *mode = base;
    CombatDrawCommand *image = base + 1;
    u32 bank;

    mode->first = 0xE3001001;
    mode->second = 0;
    image->first = 0xFD180000;
    g_display_list_cursor = base + 1;
    bank = (u32)SPRITE_IMAGES->background;
    g_display_list_cursor = base + 2;
    image->second = bank;
}

static inline void load_class_icon(u32 offset)
{
    {
        CombatDrawCommand *command = g_display_list_cursor;
        u32 address;

        command->first = 0xFD100000;
        address = (u32)(SPRITE_IMAGES->icon + offset);
        g_display_list_cursor = command + 1;
        command->second = address;
    }
    COMBAT_DRAW_PAIR(0xF5100000, 0x07014060);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x077FF080);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5102000, 0x00014060);
    COMBAT_DRAW_PAIR(0xF2000000, 0x000FC07C);
}

void func_0008c474(u8 class_id, s32 x, s32 y)
{
    u8 sprite = func_00043e18(class_id, class_id);
    u8 *bank;

    load_sprite_background();
    COMBAT_DRAW_PAIR(0xF5180000, 0x07054150);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF080);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5181000, 0x00054150);
    COMBAT_DRAW_PAIR(0xF2000000, 0x0007C07C);
    if (class_get_unit_size(class_id, class_id) == 2) {
        load_class_icon(0x3000);
        func_00087200(x, y, 0x82);
        draw_large_sprite_image(sprite);
        func_00087200(x + 6, y - 6, 0x83);
    } else {
        class_get_leadership(class_id, class_id);
        if (D_8018ECE4[class_id][0] & 0x80) {
            bank = SPRITE_IMAGES->alternate;
        } else {
            bank = SPRITE_IMAGES->small;
        }
        load_class_icon(0x1000);
        func_00087200(x, y, 0x82);
        {
            CombatDrawCommand *command = g_display_list_cursor;
            command->first = 0xE3001001;
            g_display_list_cursor = command + 1;
            command->second = 0x8000;
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        func_00087dec(bank + 0x200, bank + (sprite * 0x180 + 0x400), 16, 24);
        func_00087200(x + 10, y - 6, 0x84);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
