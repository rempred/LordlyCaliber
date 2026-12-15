/*
 * Draw the scrolling world map, paths, traveler, markers and calendar.
 * From phase 101, draw buffer3C in strips and apply the transition fade.
 */
#include "game/cold_boot_loader_79730.h"
#include "game/combat_draw_commands.h"

extern CombatDrawCommand D_801A6F58[];

#define TEXCOORD(pixel) (((u32)(pixel) * 4) & 0xFFF)
#define TEXSTART(pixel) (((u32)(pixel) << 5) & 0xFFFF)

void func_0007FFAC(void)
{
    s32 originX;
    s32 xOffset, yOffset;
    s32 fadeAlpha, stripRow;
    s32 intensity, row, screenY, x, y, alpha;

    if (!D_80197AF8 || D_80197AF8->phase < 0)
        return;
    if (D_80197AF8->phase >= 101) {
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801A6F58);
        intensity = D_80197AF8->radiusScale * 12;
        fadeAlpha = 255;
        if (intensity < 256)
            fadeAlpha = intensity;
        for (stripRow = 0; stripRow < 235; stripRow += 6) {
            COMBAT_DRAW_PAIR(0xFD10013F, (u32)D_80197AF8->buffer3C);
            COMBAT_DRAW_PAIR(0xF510A000, 0x07080200);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            {
                CombatDrawCommand *command;
                u32 column, taggedRow;
                command = g_display_list_cursor++;
                command->first = TEXCOORD(stripRow) | 0xF4000000;
                column = 0x4FC000;
                taggedRow = 0x07000000 | TEXCOORD(stripRow + 5);
                command->second = column | taggedRow;
            }
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF510A000, 0x80200);
            COMBAT_DRAW_PAIR(TEXCOORD(stripRow) | 0xF2000000, TEXCOORD(stripRow + 5) | 0x4FC000);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(TEXCOORD(stripRow + 5) | 0xE44FC000, TEXCOORD(stripRow));
            COMBAT_DRAW_PAIR(0xE1000000, TEXSTART(stripRow));
            COMBAT_DRAW_PAIR(0xF1000000, 0x10000400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE3000A01, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF6FB);
        COMBAT_DRAW_PAIR(0xE200001C, 0x5041C8);
        COMBAT_DRAW_PAIR(0xFA000000, fadeAlpha & 0xFF);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE45003C0, 0);
        COMBAT_DRAW_PAIR(0xE1000000, 0);
        COMBAT_DRAW_PAIR(0xF1000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        D_80197AF8->frame++;
        return;
    }
    COMBAT_DRAW_PAIR(0xDA380007, (u32)((u8 *)D_80197AF8 + 0x208) - 0x80000000u);
    COMBAT_DRAW_PAIR(0xDA380005, (u32)((u8 *)D_80197AF8 + 0x248) - 0x80000000u);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)((u8 *)D_80197AF8 + 0x288) - 0x80000000u);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xE3001201, 0);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_80197AF8->buffer00);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A4000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED080080, 0x480364);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF279);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000A01, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    {
        CombatDrawCommand *texture;
        texture = g_display_list_cursor++;
        x = D_80197AF8->x;
        y = D_80197AF8->y;
        texture->first = 0xD7000002;
        texture->second = 0x80008000;
    }
    for (screenY = 32; screenY < 232; screenY += 8, y += 8) {
        u32 firstColumn, lastColumn, sourceS;
        COMBAT_DRAW_PAIR(0xFD4801FF, (u32)D_80197AF8->buffer00 + 0x200);
        COMBAT_DRAW_PAIR(0xF5484000, 0x07080200);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        firstColumn = TEXCOORD(x) << 12;
        lastColumn = TEXCOORD(x + 255) << 12;
        sourceS = (u32)x << 21;
        {
            CombatDrawCommand *command;
            u32 leftY, rightY;
            command = g_display_list_cursor++;
            leftY = TEXCOORD(y);
            command->first = 0xF4000000 | firstColumn | leftY;
            rightY = TEXCOORD(y + 7);
            command->second = 0x07000000 | lastColumn | rightY;
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5484000, 0x80200);
        {
            u32 tileRow = 0xF2000000 | TEXCOORD(y);
            COMBAT_DRAW_PAIR(firstColumn | tileRow, lastColumn | TEXCOORD(y + 7));
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(TEXCOORD(screenY + 8) | 0xE447C000, TEXCOORD(screenY) | 0x80000);
        COMBAT_DRAW_PAIR(0xE1000000, sourceS | TEXSTART(y));
        COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
    world_map_draw_paths(32 - x, 32 - D_80197AF8->y);
    world_map_draw_nodes_and_markers(32 - x, 32 - D_80197AF8->y);
    xOffset = D_80197AF8->x - 32;
    yOffset = D_80197AF8->y - 32;
    world_map_draw_traveler(D_80197AF8->referenceX - xOffset, D_80197AF8->referenceY - yOffset);
    row = 0;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF2F9);
    COMBAT_DRAW_PAIR(0xE3001001, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x5041C8);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFF);
    for (screenY = 32; screenY < 224; screenY += 8, row += 8) {
        COMBAT_DRAW_PAIR(0xFD900000, (u32)D_80197AF8->buffer2C + (row << 8));
        COMBAT_DRAW_PAIR(0xF5900000, 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF3000000, 0x073FF040);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5884000, 0);
        COMBAT_DRAW_PAIR(0xF2000000, 0x3FC01C);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(TEXCOORD(screenY + 8) | 0xE447C000, TEXCOORD(screenY) | 0x80000);
        COMBAT_DRAW_PAIR(0xE1000000, 0);
        COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF279);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x4FC3BC);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    if (D_80197AF8->alpha)
        func_00082924();
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    world_map_load_paletted_tile(D_80197AF8->buffer04 + 0xC0,
                  D_80197AF8->buffer04 + (((D_80197AF8->frame & 12) << 5) + 0x4F0),
                  16, 16, 0);
    if (D_80197AF8->field50)
        world_map_draw_tile(D_80197AF8->offsetX, D_80197AF8->offsetY, 6);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_80197AF8->buffer38);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    originX = 0;
    for (row = 0; row < 224; row += 6) {
        u32 screenRight, screenLeft;
        COMBAT_DRAW_PAIR(0xFD48008F, (u32)D_80197AF8->buffer38 + 0x20);
        COMBAT_DRAW_PAIR(0xF5482400, 0x07080200);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(TEXCOORD(row) | 0xF4000000, TEXCOORD(row + 5) | 0x0723E000);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5402400, 0x80200);
        screenRight = TEXCOORD(originX + 302) << 12;
        screenLeft = (u32)(originX + 14) << 14;
        {
            CombatDrawCommand *cmd;
            cmd = g_display_list_cursor++;
            cmd->first = 0xF2000000 | TEXCOORD(row);
            cmd->second = TEXCOORD(row + 5) | 0x47C000;
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        {
            CombatDrawCommand *cmd;
            u32 word;
            cmd = g_display_list_cursor++;
            word = 0xE4000000 | TEXCOORD(row + 21);
            cmd->first = screenRight | word;
            cmd->second = screenLeft | TEXCOORD(row + 15);
        }
        COMBAT_DRAW_PAIR(0xE1000000, TEXSTART(row));
        COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
    COMBAT_DRAW_PAIR(0xD7000000, 0x80008000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000A01, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    if (D_80197AF8->pathIndex >= 0)
        world_map_draw_node_label(24, 22);
    world_map_draw_calendar_date(150, 203);
    if (D_80197AF8->fade) {
        alpha = 255 - D_80197AF8->radiusScale * 12;
        if (alpha > 255)
            alpha = 255;
        else if (alpha < 0)
            alpha = 0;
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE3000A01, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF6FB);
        COMBAT_DRAW_PAIR(0xE200001C, 0x5041C8);
        COMBAT_DRAW_PAIR(0xFA000000, alpha & 0xFF);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE45003C0, 0);
        COMBAT_DRAW_PAIR(0xE1000000, 0);
        COMBAT_DRAW_PAIR(0xF1000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
    D_80197AF8->frame++;
    if (D_80197AF8->timer)
        D_80197AF8->timer--;
}
