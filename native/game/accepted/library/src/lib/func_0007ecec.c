#include "common/bcopy.h"
#include "game/cold_boot_loader_79730.h"
#include "game/combat_draw_commands.h"
#include "game/cold_boot_loader_panels.h"

void func_000523b4(s32 alpha);

typedef struct { s16 x, y; u8 padding[12]; } LoaderVertex;
typedef struct { u8 padding[16]; LoaderVertex *vertices; } LoaderGraphics;
extern LoaderGraphics *g_active_frame_buffers;
extern u16 D_800E79E0;
extern u8 D_800E9C0E;
extern LoaderVertex D_801A6F18[];
extern CombatDrawCommand D_801A7820[], D_801A7858[];

#define QUARTER(v) ((s16)((v) * 4))
#define EDGE(v) ((u32)(QUARTER(v) > 0 ? QUARTER(v) : 0) & 0xFFF)
#define STEP(v) (((s32)QUARTER(v) * 1024) >> 7)
#define NEGATIVE(v) ((v) < 0 ? (v) : 0)

void func_0007ecec(Panel *panel, s32 index)
{
    s32 x = panel->field2C, y = panel->field30;
    s32 i, left, selectionOffset, vertexX, labelX;

    if (D_800E9C0E) {
        left = D_80197AF8->count * 9;
        left = 160 - left;
        selectionOffset = D_80197AF8->selection * 18;
        labelX = left + selectionOffset;
        vertexX = 160 - selectionOffset;
        vertexX -= left;
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xED000000, 0x4FC3BC);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        D_801A6F18[0].x = vertexX + 23;
        D_801A6F18[1].x = vertexX + 23;
        D_801A6F18[2].x = vertexX - 41;
        D_801A6F18[2].y = D_801A6F18[1].y = -32;
        D_801A6F18[3].y = D_801A6F18[0].y = 0;
        D_801A6F18[3].x = vertexX - 41;
        COMBAT_DRAW_PAIR(0xFA000000, -1);
        memcpy(D_801A6F18, g_active_frame_buffers->vertices + D_800E79E0, 64);
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801A7820);
        COMBAT_DRAW_PAIR(0xFD180000, (u32)D_80197AF8->buffer24);
        COMBAT_DRAW_PAIR(0xF5180000, 0x07054150);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF3000000, 0x073FF080);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5181000, 0x54150);
        COMBAT_DRAW_PAIR(0xF2000000, 0x7C07C);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0x01004008, (u32)(g_active_frame_buffers->vertices + D_800E79E0));
        D_800E79E0 += 4;
        COMBAT_DRAW_PAIR(0x06000204, 0x406);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801A7858);
        func_0007e4f0(D_80197AF8->buffer20, (u8 *)D_80197AF8->buffer1C +
                     D_80197AF8->choices[D_80197AF8->selection] * 0x2D8, 112, 13, 0);
        func_0007e7ac(labelX - 44, y + 26, 22);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
    func_000523b4(*(s16 *)((u8 *)panel + index * 2 + 0x18));
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    func_0007e4f0((u8 *)D_80197AF8->buffer10 + 0x500, (u8 *)D_80197AF8->buffer0C + 0x3CC8, 32, 22, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    for (i = 0; i < D_80197AF8->count; i++) {
        s32 offset = i * 18 + 2;
        if (i == D_80197AF8->selection) {
            COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFFFF);
        } else {
            COMBAT_DRAW_PAIR(0xFA000000, 0x606060FF);
        }

        func_0007e7ac(x + offset, y + 2, 1);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_80197AF8->buffer18);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)D_80197AF8->buffer14);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5480400, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x3C1FC);
    for (i = 0; i < D_80197AF8->count; i++) {
        s32 offset = i * 18 + 3;
        s32 texture, vertical, digitX, digitY;
        CombatDrawCommand *command;

        digitY = y + 4;
        texture = D_80197AF8->choices[i];
        if (i == D_80197AF8->selection) {
            COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFFFF);
        } else {
            COMBAT_DRAW_PAIR(0xFA000000, 0x606060FF);
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        digitX = x + offset;
        command = g_display_list_cursor++;
        command->first = 0xE4000000 | (EDGE(digitX + 16) << 12) | EDGE(digitY + 16);
        command->second = (EDGE(digitX) << 12) | EDGE(digitY);

        command = g_display_list_cursor++;
        command->first = 0xE1000000;
        vertical = texture * 512;
        command->second =
            ((u32)(0 - (QUARTER(digitX) < 0 ? NEGATIVE(STEP(digitX)) : 0)) << 16) |
            ((vertical - (digitY * 4 < 0 ? NEGATIVE(STEP(digitY)) : 0)) & 0xFFFF);
        COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}
