#include "game/character_display_records.h"
#include "game/character_record.h"
#include "game/combat_draw_commands.h"
#include "game/icon_coordinate.h"

typedef struct {
    u8 *first;
    u8 pad04[4];
    u8 *second;
    u8 pad0C[0x88];
    u8 *slot_texture;
} SlotTextures;

extern SlotTextures *D_801ED5C0;
extern u8 D_801969BA[][11], D_8018ECE4[][6], D_80187C59[][0x48];
extern u8 D_8021B59D, D_8021B5B8, D_8021B59E, D_8021B5C0;
extern s32 D_8021B5A8, D_8021B5B4, D_8021B4B8[][2];
extern u8 *D_8021B5BC, *D_801F0BCC;
extern u8 D_80213648[], D_80212768[], D_801F39B0[], D_801F3A10[];
extern u8 D_80212518[], D_80212410[], D_8018F480;
extern s32 func_00043e18(s32 primary, s32 secondary);
extern void func_0015239C(u32 palette);
extern void func_00152448(u32 palette);
extern void func_001520E0(void *palette, void *image, u16 width, u16 height, u16 mode);

#define XY(x, y) (((((u32)(x) * 4) & 0xFFF) << 12) | (((u32)(y) * 4) & 0xFFF))

void func_0018DC84(void)
{
    s32 origin_x, origin_y;
    s32 index, x, y, selected_slot;
    u8 member, sprite;
    u8 *bank, *palette;
    SlotTextures *textures;
    if (!D_8021B59D || !D_801ED5C0) return;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
    COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | D_8021B5B8);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    func_0015239C((u32)D_8021B5BC);
    for (index = 0; index < 56; index++) {
        COMBAT_DRAW_PAIR(0xFD500000, (u32)(D_8021B5BC + 0x200 + index * 0x1E0));
        COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF3000000, 0x070EF045);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5483C00, 0);
        COMBAT_DRAW_PAIR(0xF2000000, 0x3BC004);
        func_00151F40(40, 94 + index * 2, 93);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)D_801ED5C0->slot_texture);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400400, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x7C1FC);
    origin_x = 58;
    origin_y = 114;
    for (index = 0; index < 5; index++) {
        if (index == D_8021B59E) palette = D_80212768;
        else if (index == D_8021B5A8) palette = D_801F39B0 + 96;
        else palette = D_801F39B0;
        func_00152448((u32)palette);
        func_00151F40(origin_x + D_8021B4B8[index][0] + 1, origin_y + D_8021B4B8[index][1] + 1, 92);
    }
    textures = D_801ED5C0;
    for (index = 0; index < 5; index++) {
        {
            s32 offset = D_8021B5B4 * 11;
            u8 *members = (u8 *)D_801969BA + offset;
            member = members[index];
        }
        if (member != 255) {
            s32 primary, secondary;
            s32 display_class;
            s32 input_class, fallback_class;
            u8 leader;
            leader = D_801971F2[member].members[0];
            x = origin_x + D_8021B4B8[index][0] + 8;
            y = origin_y + D_8021B4B8[index][1] + 14;
            primary = g_player_character_records[leader].record.primary_class_id;
            secondary = g_player_character_records[leader].record.secondary_class_id;
            display_class = primary;
            input_class = (u8)primary;
            fallback_class = (u8)secondary;
            sprite = func_00043e18(input_class, fallback_class);
            if (D_80187C59[input_class][0] != fallback_class) {
                primary = secondary;
            } else {
                primary = display_class;
            }
            display_class = primary;
            bank = (D_8018ECE4[display_class][0] & 0x80) ? textures->second : textures->first;
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            func_0015239C((u32)(bank + 0x200));
            COMBAT_DRAW_PAIR(0xFD500000, (u32)(bank + 0x400 + sprite * 0x180));
            COMBAT_DRAW_PAIR(0xF5500000, 0x07080200);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x070BF400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5480400, 0x00080200);
            COMBAT_DRAW_PAIR(0xF2000000, 0x3C05C);
            func_00151F40(x, y - 24, 94);
            if (index == 0) {
                u32 right_bits, bottom_bits;
                right_bits = (((u32)(x + 22) * 4) & 0xFFF) << 12;
                D_8018F480 = 1;
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xE3001001, 0);
                COMBAT_DRAW_PAIR(0xFD100000, (u32)D_801F0BCC);
                COMBAT_DRAW_PAIR(0xF5100000, 0x07080200);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF3000000, 0x070D7156);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xF5100C00, 0x00080200);
                COMBAT_DRAW_PAIR(0xF2000000, 0x5C020);
                bottom_bits = (((u32)(y - 13) * 4) & 0xFFF) | 0xE4000000;
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(right_bits | (bottom_bits & 0xFF000FFF), XY(x + 12, y - 22));
                COMBAT_DRAW_PAIR(0xE1000000, 0x01000000);
                COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                D_8018F480 = 2;
                COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
            }
        }
    }
    selected_slot = D_8021B59E;
    x = origin_x + D_8021B4B8[selected_slot][0] + 11;
    y = origin_y + D_8021B4B8[selected_slot][1] - 30;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    {
        s32 offset = D_8021B5C0 & 15;
        func_001520E0(D_80212518, D_80212410, 16, 32, 2);
        func_00151F40(x, y + offset, 63);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    if (D_8021B5A8 == -1) {
        if (D_8021B5C0 & 0x80) {
            D_8021B5C0--;
            if (!(D_8021B5C0 & 15)) D_8021B5C0 &= 0x7F;
        } else {
            D_8021B5C0++;
            if ((D_8021B5C0 & 15) >= 5) D_8021B5C0 |= 0x80;
        }
    }
}
