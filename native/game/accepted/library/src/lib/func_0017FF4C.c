#include "game/battle_clash.h"
#include "game/scenario_17f9c0.h"
#include "game/character_record.h"
#include "game/character_display_records.h"
#include "game/combat_draw_commands.h"

extern u8 D_8021E120, D_8021E121, D_8021E122, D_8021AB98;
extern u8 D_80213648[], D_802179B0[], D_80217BB0[], D_8021A3B0[], D_802178B0[], D_8021A730[];
extern u8 *D_80214F54[];
extern u16 *D_80214E88[];

#define QUARTER_PIXEL(value) ((s32)((u32)(value) << 2))
#define CLIPPED_PIXEL(value) ((s16)QUARTER_PIXEL(value) > 0 ? (s16)QUARTER_PIXEL(value) : 0)
#define TEXTURE_STEP(value) (((s16)QUARTER_PIXEL(value) * 1024) >> 7)
#define CLIPPED_STEP(value) (TEXTURE_STEP(value) < 0 ? TEXTURE_STEP(value) : 0)
#define TEXTURE_S(left, start) ((start) - ((s16)QUARTER_PIXEL(left) < 0 ? CLIPPED_STEP(left) : 0))
#define TEXTURE_T(top) (0 - (QUARTER_PIXEL(top) < 0 ? CLIPPED_STEP(top) : 0))

#define DRAW_TEXTURE_RECT(left, top, right, bottom, start_s) { \
    CombatDrawCommand *rectangle = g_display_list_cursor++; \
    rectangle->first = COMBAT_DRAW_FIELD(CLIPPED_PIXEL(right), 12, 12) | \
        ((COMBAT_DRAW_FIELD(CLIPPED_PIXEL(bottom), 0, 12) | 0xE4000000) & 0xFF000FFF); \
    rectangle->second = COMBAT_DRAW_FIELD(CLIPPED_PIXEL(left), 12, 12) | \
                        COMBAT_DRAW_FIELD(CLIPPED_PIXEL(top), 0, 12); \
    { \
        CombatDrawCommand *origin = rectangle + 1; \
        g_display_list_cursor = rectangle + 2; \
        origin->first = 0xE1000000; \
        origin->second = COMBAT_DRAW_FIELD(TEXTURE_S(left, start_s), 16, 16) | \
                         COMBAT_DRAW_FIELD(TEXTURE_T(top), 0, 16); \
    } \
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
}

void func_0017FF4C(void)
{
    s32 portrait_strip;
    s32 index, x, y, texture_column, tile_words;
    u8 icon_height, icon_index;
    s32 base_x = 97, base_y = 119;
    s32 alpha = D_8021E120 + 16;

    if (alpha > 255) {
        alpha = 255;
    }
    D_8021E120 = alpha;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | alpha);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_802179B0);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    /* Draw the background in eight full strips and a seven-pixel final strip. */
    for (index = 0; index < 8; index++) {
        COMBAT_DRAW_PAIR(0xFD500000, (u32)(D_80217BB0 + index * 0x500));
        COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF3000000, 0x0727F080);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5482000, 0);
        COMBAT_DRAW_PAIR(0xF2000000, 0x1FC024);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        DRAW_TEXTURE_RECT(base_x, base_y + index * 10, base_x + 128, base_y + (index * 10 + 10), 0);
    }
    COMBAT_DRAW_PAIR(0xFD500000, (u32)D_8021A3B0);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x071BF080);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5482000, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x1FC018);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    DRAW_TEXTURE_RECT(base_x, base_y + (index * 10), base_x + 128, base_y + 87, 0);

    for (index = 0; index < 2; index++) {
        x = base_x + 25;
        y = base_y + 8;
        if (index == 0) {
            icon_index = D_8021E121;
        } else {
            icon_index = D_8021E122;
        }
        switch (icon_index) {
        case 0:
            icon_index = 0;
            x += 8;
            break;
        case 1:
            icon_index = 3;
            y += 13;
            break;
        case 2:
            icon_index = 2;
            x += 21;
            y += 18;
            break;
        case 3:
            icon_index = 1;
            x += 28;
            y += 6;
            break;
        }
        if (index == 0) {
            x += 30;
            y += 32;
        }
        icon_height = 12;
        if (icon_index == 3) {
            icon_height = 11;
        }
        COMBAT_DRAW_PAIR(0xFD100000, (u32)(D_802178B0 + (((D_8021AB98 & 15) >> 1) + index * 4) * 32));
        COMBAT_DRAW_PAIR(0xE8000000, 0);
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFD500000, (u32)(D_8021A730 + icon_index * 0x120));
        COMBAT_DRAW_PAIR(0xF5500000, 0x07040100);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        {
            CombatDrawCommand *block;
            tile_words = ((icon_height * 24 + 1) >> 1) - 1;
            block = g_display_list_cursor;
            g_display_list_cursor = block + 1;
            block->first = 0xF3000000;
            if (tile_words >= 0x800) {
                tile_words = 0x7FF;
            }
            block->second = 0x070002AB | ((tile_words & 0xFFF) << 12);
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5480600, 0x40100);
        COMBAT_DRAW_PAIR(0xF2000000, 0x5C000 | (((icon_height - 1) * 4) & 0xFFF));
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        DRAW_TEXTURE_RECT(x, y, x + 24, y + icon_height, 0);
    }
    if (D_8021AB98 & 0x80) {
        if (!(D_8021AB98 & 15)) {
            D_8021AB98 = 0;
        } else {
            D_8021AB98--;
        }
    } else {
        D_8021AB98++;
        if (D_8021AB98 >= 8) {
            D_8021AB98 = 0x87;
        }
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000A01, 0x100000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFC11A7FF, 0xFFFFFE38);
    COMBAT_DRAW_PAIR(0xE3001001, 0);
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | D_8021E120);
    COMBAT_DRAW_PAIR(0xE7000000, 0);

    base_x = 161;
    base_y = 146;

    for (index = 0; index < 2; index++) {
        u8 large_portrait = 0;
        if (index == 0) {
            texture_column = (D_8021E121 < 2) << 5;
        } else {
            texture_column = (D_8021E122 < 2) << 5;
            if (g_scenario_character_records[D_801971F2[g_battle_side1_source.squad_index].members[0]].primary_class_id == 0x87) {
                large_portrait = 1;
            }
        }
        portrait_strip = 0;
        if (!large_portrait) {
            COMBAT_DRAW_PAIR(0xFD100000, (u32)D_80214E88[index]);
            COMBAT_DRAW_PAIR(0xF5100000, 0x07054150);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x073FF100);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5101000, 0x54150);
            COMBAT_DRAW_PAIR(0xF2000000, 0x7C07C);
            COMBAT_DRAW_PAIR(0xFD900000, (u32)D_80214F54[index]);
            COMBAT_DRAW_PAIR(0xF5900100, 0x07054150);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x070FF400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5800500, 0x01054150);
            COMBAT_DRAW_PAIR(0xF2000000, 0x0107C07C);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            DRAW_TEXTURE_RECT(base_x, base_y, base_x + 32, base_y + 32, texture_column << 5);
        } else {
            u8 *palette_data, *image_data;
            s32 palette_offset;
            image_data = D_80214F54[index];
            palette_data = (u8 *)D_80214E88[index];

            base_x = 120;
            base_y = 111;
            for (; portrait_strip < 2; portrait_strip++, base_y = 111 + portrait_strip * 20) {
                palette_offset = portrait_strip * 0x780;
                COMBAT_DRAW_PAIR(0xFD100000, (u32)(palette_data + palette_offset));
                COMBAT_DRAW_PAIR(0xF5100000, 0x07040100);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF3000000, 0x073BF0AB);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xF5101800, 0x40100);
                COMBAT_DRAW_PAIR(0xF2000000, 0xBC04C);
                COMBAT_DRAW_PAIR(0xFD900000, (u32)(image_data + portrait_strip * 0x1E0));
                COMBAT_DRAW_PAIR(0xF5900100, 0x07040100);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF3000000, 0x070EF2AB);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xF5800700, 0x01040100);
                COMBAT_DRAW_PAIR(0xF2000000, 0x010BC04C);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                DRAW_TEXTURE_RECT(base_x, base_y, base_x + 48, base_y + 20, 0);

            }
        }
        base_x = 130;
        base_y = 115;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000A01, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
}
