#include "game/army_org.h"
#include "game/combat_draw_commands.h"

extern s16 D_801EEDD4[][2];
extern u32 D_801EEDA8[];

#define FIELD COMBAT_DRAW_FIELD
#define WORDS_PER_LINE(w) (1 > (w) / 8 ? 1 : (w) / 8)
#define LOAD_COUNT(w, h) ((((w) * (h) + 1) >> 1) - 1)
#define DXT(w) ((2048 + WORDS_PER_LINE(w) - 1) / WORDS_PER_LINE(w))
#define RECT_FIRST(x, y) ((0xE4000000 | FIELD((x) * 4, 12, 12)) | FIELD((y) * 4, 0, 12))

void func_00090afc(s32 x, s32 y, u8 index)
{
    s16 width, height, strip;
    s32 row, final_strips;
    u32 image_offset;

    if (index != 0) {
        index--;
        image_offset = D_801EEDA8[index];
        width = D_801EEDD4[index][0];
        height = D_801EEDD4[index][1];
        row = 0;
        final_strips = 0;
        strip = 2048 / width;
        do {
            {
                CombatDrawCommand *command = g_display_list_cursor;
                u32 address;
                command->first = 0xFD500000;
                address = *(u32 *)(g_army_org_workspace + 0x64) + image_offset + width * row;
                g_display_list_cursor = command + 1;
                command->second = address;
            }
            COMBAT_DRAW_PAIR(0xF5500000, 0x07080200);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x07000000 |
                FIELD(LOAD_COUNT(width, strip) < 2047 ? LOAD_COUNT(width, strip) : 2047, 12, 12) |
                FIELD(DXT(width), 0, 12));
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5480000 | FIELD((width + 7) >> 3, 9, 9), 0x00080200);
            COMBAT_DRAW_PAIR(0xF2000000, FIELD((width - 1) * 4, 12, 12) | FIELD((strip - 1) * 4, 0, 12));
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(RECT_FIRST(x + width, y + row + strip), FIELD(x * 4, 12, 12) | FIELD((y + row) * 4, 0, 12));
            COMBAT_DRAW_PAIR(0xE1000000, 0);
            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            row += strip;
            if (strip >= height - row) {
                strip = height - row;
                final_strips++;
            }
        } while (final_strips < 2);
    }
}
