#include "game/scenario_loader_1a4c10.h"
#include "game/scenario_loader_draw.h"
#include "game/scenario_item_views.h"

typedef struct {
    s32 x, y;
} SlotPosition;
extern SlotPosition D_80219560[5];
extern u8 D_8021965C, D_80219648, D_80219619[5], D_8021965D, D_80219618;
extern u8 *D_80219614, **D_801ED5C0;
extern u8 D_801969BA[][11];
extern s32 D_80219664, D_8021964C;
extern u8 D_80187C59[][72], D_8018ECE4[][6];
extern u8 D_80213648[], D_801F3A10[], D_801F39B0[], D_80212768[], D_80212518[], D_80212410[];
void func_0015239C(u32 palette);
s32 func_00043e18(s32 primary, s32 secondary);

#define LOAD_TILE(image, load_tile, tile_flags, block, render_tile, extent)                                  \
    {                                                                                                        \
        COMBAT_DRAW_PAIR(0xFD500000, (u32)(image));                                                          \
        COMBAT_DRAW_PAIR(0xF5500000, (load_tile));                                                           \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF3000000, (block));                                                               \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR((render_tile), (tile_flags));                                                       \
        COMBAT_DRAW_PAIR(0xF2000000, (extent));                                                              \
    }

void func_001A6D5C(void)
{
    s32 slot, x, y, bounce;
    s32 left = 58, top = 114;
    u8 **images;
    if (!D_8021965C || !D_801ED5C0)
        return;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
    COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | D_80219648);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    func_0015239C((u32)D_80219614);
    for (slot = 0; slot < 56; slot++) {
        LOAD_TILE(D_80219614 + (slot * 480 + 512), 0x07000000, 0, 0x070EF045, 0xF5483C00, 0x003BC004);
        func_00151F40(40, 94 + slot * 2, 0x5D);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);

    LOAD_TILE(D_801ED5C0[0x94 / 4], 0x07000000, 0, 0x073FF400, 0xF5400400, 0x0007C1FC);
    for (slot = 0; slot < 5; slot++) {
        if (D_80219664 != -1 && D_80219619[slot])
            func_00152448((u32)D_801F3A10);
        else if (slot == D_8021965D)
            func_00152448((u32)D_80212768);
        else
            func_00152448((u32)D_801F39B0);
        func_00151F40(left + D_80219560[slot].x + 1, top + D_80219560[slot].y + 1, 0x5C);
    }
    images = D_801ED5C0;
    for (slot = 0; slot < 5; slot++) {
        u8 *row = D_801969BA[D_8021964C];
        s32 squad = row[slot];
        s32 primary, secondary;
        s32 primary_argument, secondary_argument;
        s32 sheet_class;
        u8 sprite;
        u8 *sheet;
        s32 member_id;
        ScenarioGroup *formation;
        if (squad == 255)
            continue;
        formation = &D_801971F2[squad];
        x = left + D_80219560[slot].x + 8;
        member_id = formation->members[0];
        y = top + D_80219560[slot].y + 14;
        primary = g_player_character_records[member_id].primary_class_id;
        secondary = g_player_character_records[member_id].secondary_class_id;
        sheet_class = primary;
        primary_argument = (u8)primary;
        secondary_argument = (u8)secondary;
        sprite = func_00043e18(primary_argument, secondary_argument);
        if (D_80187C59[primary_argument][0] != secondary_argument)
            primary = secondary;
        else
            primary = sheet_class;
        sheet_class = primary;
        sheet = (D_8018ECE4[sheet_class][0] & 0x80) ? images[2] : images[0];
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        func_0015239C((u32)(sheet + 512));
        LOAD_TILE(sheet + (sprite * 384 + 1024), 0x07080200, 0x80200, 0x070BF400, 0xF5480400, 0x3C05C);
        func_00151F40(x, y - 24, 0x5E);
        if (slot == 0) {
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            D_8018F480 = 1;
            COMBAT_DRAW_PAIR(0xE3001001, 0);
            COMBAT_DRAW_PAIR(0xFD100000, (u32)D_801F0BCC);
            COMBAT_DRAW_PAIR(0xF5100000, 0x07080200);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x070D7156);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5100C00, 0x80200);
            COMBAT_DRAW_PAIR(0xF2000000, 0x5C020);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR((0xE4000000 | COMBAT_DRAW_FIELD((x + 22) * 4, 12, 12)) |
                                 COMBAT_DRAW_FIELD((y - 13) * 4, 0, 12),
                             XY_WORD((x + 12) * 4, (y - 22) * 4));
            COMBAT_DRAW_PAIR(0xE1000000, 0x01000000);
            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            D_8018F480 = 2;
            COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        }
    }
    x = left + D_80219560[D_8021965D].x + 11;
    y = top + D_80219560[D_8021965D].y - 30;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    bounce = D_80219618 & 15;
    func_001520E0(D_80212518, D_80212410, 16, 32, 2);
    func_00151F40(x, y + bounce, 0x3F);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    if (D_80219618 & 0x80) {
        if ((--D_80219618 & 15) == 0)
            D_80219618 &= 0x7F;
    } else if ((++D_80219618 & 15) >= 5)
        D_80219618 |= 0x80;
}
