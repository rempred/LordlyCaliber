#include "game/scenario_19c760.h"
#include "game/scenario_loader_draw.h"
#include "game/scenario_item_views.h"

typedef struct {
    u8 *small, *large, *alternate;
    u8 pad0C[0x88];
    u8 *tile, *meter;
} FormationTextures;
extern FormationTextures *D_801ED5C0;
extern u8 *D_801ED5B8, *D_801ED5BC;
extern u8 D_801F39B0[], D_801F3A10[], D_80212768[], D_8021B4D6, D_8021B4F0[], D_8021B4A8[], D_801F3A48;
extern u8 D_80191010[], D_80187C59[][72], D_8018ECE4[][6], D_80212518[], D_80212410[], D_80213648[];
extern s32 D_8021B508;
extern u16 g_player_soldier_hp_table[];
extern int func_00043e18(int primary, int secondary), func_0005c110(int flag);
extern u8 class_get_unit_size(int primary, int secondary);
extern void func_0019E164(s32, s32, s32, s32, s32, s32);
extern void func_0019FD64(s32, s32, s32, s32);

#define DRAW_SLOT_TILE()                                                                                     \
    {                                                                                                        \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xE200001C, 0x504240);                                                              \
        COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);                                                            \
        COMBAT_DRAW_PAIR(0xFA000000, ((u8)PANEL_ALPHA(panel, page) | 0xFFFFFF00u));                          \
        COMBAT_DRAW_PAIR(0xFD500000, (u32)D_801ED5C0->tile);                                                 \
        COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);                                                            \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF3000000, 0x073FF400);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF5400400, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF2000000, 0x7C1FC);                                                               \
    }

#define LOAD_SPRITE_PALETTE(address)                                                                         \
    {                                                                                                        \
        COMBAT_DRAW_PAIR(0xFD100000, (u32)(address));                                                        \
        COMBAT_DRAW_PAIR(0xE8000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);                                                            \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
    }
#define LOAD_SPECIAL_SPRITE()                                                                                \
    {                                                                                                        \
        COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);                                                            \
        COMBAT_DRAW_PAIR(0xFD500000, (u32)(textures->small + 0x400 + icon * 0x180));                         \
        COMBAT_DRAW_PAIR(0xF5500000, 0x07080200);                                                            \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF3000000, 0x070BF400);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF5480400, 0x80200);                                                               \
        COMBAT_DRAW_PAIR(0xF2000000, 0x3C05C);                                                               \
    }

#define SET_MEMBER_PALETTE()                                                                                 \
    {                                                                                                        \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xE200001C, 0x504240);                                                              \
        COMBAT_DRAW_PAIR(0xFCFF9BFF, 0xFF34FE7F);                                                            \
        COMBAT_DRAW_PAIR(0xFB000000, 0xFF);                                                                  \
        COMBAT_DRAW_PAIR(0xFD100000, (u32)(palette + 0x200));                                                \
        COMBAT_DRAW_PAIR(0xE8000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);                                                            \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
    }

#define LOAD_MEMBER_SPRITE(image)                                                                            \
    {                                                                                                        \
        COMBAT_DRAW_PAIR(0xFD500000, (u32)(image + 0x400 + icon * 0x180));                                   \
        COMBAT_DRAW_PAIR(0xF5500000, 0x07080200);                                                            \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF3000000, 0x070BF400);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF5480400, 0x80200);                                                               \
        COMBAT_DRAW_PAIR(0xF2000000, 0x3C05C);                                                               \
    }

#define LOAD_LARGE_SPRITE()                                                                                  \
    {                                                                                                        \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xFD100000, (u32)(large_palette + 0x200));                                          \
        COMBAT_DRAW_PAIR(0xE8000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);                                                            \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xE200001C, 0x504240);                                                              \
        COMBAT_DRAW_PAIR(0xFCFF9BFF, 0xFF34FE7F);                                                            \
        COMBAT_DRAW_PAIR(0xFB000000, 0xFF);                                                                  \
        COMBAT_DRAW_PAIR(0xFD500000, (u32)(textures->large + 0x400 + icon * 0x380));                         \
        COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);                                                            \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF3000000, 0x071BF200);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF5480800, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF2000000, 0x7C06C);                                                               \
    }

#define LOAD_METER()                                                                                         \
    {                                                                                                        \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xFD100000, (u32)D_801ED5C0->meter);                                                \
        COMBAT_DRAW_PAIR(0xE8000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);                                                            \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xFD500000, (u32)(D_801ED5C0->meter + 0x20));                                       \
        COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);                                                            \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF3000000, 0x073FF200);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF5400800, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF2000000, 0xFC0FC);                                                               \
    }

#define SET_CURSOR_MODE()                                                                                    \
    {                                                                                                        \
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);                                                       \
        COMBAT_DRAW_PAIR(0xE3000C00, 0);                                                                     \
    }

void func_001A0264(Panel *panel, s32 page)
{
    s32 slot, x, y;
    if (!PANEL_ALPHA(panel, page))
        return;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, page));
    x = 124;
    y = 185;
    for (slot = 0; slot < 4; y -= 12, x += 38, slot++) {
        DRAW_SLOT_TILE();
        if (D_8021B508 != -1 && ((21 - slot) == D_8021B508 || D_8021B4F0[21 - slot]))
            func_00152448((u32)D_801F3A10);
        else if (D_8021B4D6 == 21 - slot)
            func_00152448((u32)D_80212768);
        else
            func_00152448((u32)D_801F39B0);
        func_00151F40(x, y, 0x5C);
    }
    x = 124;
    y = 185;
    for (slot = 21; slot >= 18; x += 38, y -= 12, slot--) {
        u8 member = D_8021B4A8[slot];
        FormationTextures *textures;
        if (member) {
            u8 icon, size;
            u8 primary, secondary, sheet_class;
            s32 primary_arg, secondary_arg;
            u8 *palette, *large_palette;
            textures = D_801ED5C0;
            if (member >= 100) {
                icon = func_00040FF4(0, member) - 1;
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
                COMBAT_DRAW_PAIR(0xFCFF9BFF, 0xFF34FE7F);
                COMBAT_DRAW_PAIR(0xFB000000, 0xFF);
                if ((D_80191010[member] >> 2) & 1) {
                    LOAD_SPRITE_PALETTE(D_801ED5BC);
                } else {
                    LOAD_SPRITE_PALETTE(textures->small + 0x200);
                }
                LOAD_SPECIAL_SPRITE();
                func_0019E164(x + 7, y - 11, x + 23, y + 13, 0, 0);
            } else {
                u8 hp_low = (u8)g_player_character_records[member].hp;
                u8 variant = g_player_character_records[member].status_flags & 4;
                primary = g_player_character_records[member].primary_class_id;
                secondary = g_player_character_records[member].secondary_class_id;
                sheet_class = primary;
                primary_arg = (u8)primary;
                secondary_arg = (u8)secondary;
                size = class_get_unit_size(primary_arg, secondary_arg);
                icon = func_00043e18(primary_arg, secondary_arg);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                switch (size) {
                case 1:
                    if (D_80187C59[primary_arg][0] != secondary_arg)
                        primary = secondary;
                    else
                        primary = sheet_class;
                    sheet_class = primary;
                    if (!hp_low) {
                        palette = D_801ED5B8;
                        if (D_8018ECE4[sheet_class][0] & 0x80)
                            palette += 0x400;
                    } else if (variant) {
                        palette = D_801ED5BC;
                        if (D_8018ECE4[sheet_class][0] & 0x80)
                            palette += 0x400;
                    } else
                        palette = D_8018ECE4[sheet_class][0] & 0x80 ? textures->alternate : textures->small;
                    SET_MEMBER_PALETTE();
                    palette = D_8018ECE4[sheet_class][0] & 0x80 ? textures->alternate : textures->small;
                    LOAD_MEMBER_SPRITE(palette);
                    func_0019E164(x + 7, y - 11, x + 23, y + 13, 0, 0);
                    break;
                case 2:
                    if (!hp_low)
                        large_palette = D_801ED5B8 + 0x800;
                    else if (variant)
                        large_palette = D_801ED5BC + 0x800;
                    else
                        large_palette = textures->large;
                    LOAD_LARGE_SPRITE();
                    func_0019E164(x - 1, y - 15, x + 31, y + 13, 0, 0);
                }
            }
        }
        if (!func_0005c110(0x27) && member) {
            u16 current, maximum, visible;

            LOAD_METER();
            visible = 1;
            if (member >= 100) {
                current = g_player_soldier_hp_table[member];
                maximum = D_80190F82.pool.maximum;
                visible = current != 0;
            } else {
                current = g_player_character_records[member].hp;
                maximum = g_player_character_records[member].max_hp;
            }
            if (visible) {
                func_0019FD64(x + 7, y + 8, current, maximum);
                if (current)
                    func_0019FF9C(x + 7, y + 5, current, -3);
            }
        }
    }
    if (D_8021B4D6 >= 18) {
        int offset;
        s32 bob, left, top;
        SET_CURSOR_MODE();
        offset = 21 - D_8021B4D6;
        left = 135 + offset * 38;
        top = 155 - offset * 12;
        bob = D_801F3A48 & 15;
        func_001520E0(D_80212518, D_80212410, 16, 32, 2);
        func_00151F40(left, top + bob, 0x3F);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}
