/*
 * Draw the route target indicator for Stronghold, Unit or Location mode.
 * Map state 0x2A uses the separate Target label in place of the mode choices.
 */
#include "game/scenario_loader_165fc0.h"
#include "common/types.h"
#include "game/combat_draw_commands.h"
#include "game/texture_load_calls.h"

extern u8 D_8018F480;
extern struct { s32 state; s32 field04, field08; } D_801F0DE0;
extern s8 D_801F0E13;
extern struct { u8 style; u8 flags; } D_801F105E;
extern const u16 D_8021F1B0[];
extern const u16 D_8021F1D0[];
extern const u8 D_8021F1F8[];
extern const u8 D_8021F708_165FC0[];
extern const u16 D_8021F888_165FC0[];
extern const u16 D_80220728[];
extern u8 D_80220C08;

static __inline__ int offset_coordinate(int offset, int edge) { return offset + edge; }

#define DRAW_RECTANGLE(right, bottom, left, top) \
    COMBAT_DRAW_PAIR((((u32)(right) << 14) | 0xE4000000) | ((u32)(bottom) << 2), \
                     ((u32)(left) << 14) | ((u32)(top) << 2))

void func_0016ECA0(void)
{
    s32 texture_s;
    s32 origin_x, origin_y;
    s32 x_offset;

    if (D_801F0E13 == 1)
        return;
    origin_x = 20;
    origin_y = 10;
    D_8018F480 = 2;
    COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF279);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_8021F1B0);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)D_8021F1F8);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07080200);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x07287156);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5480C00, 0x80200);
    COMBAT_DRAW_PAIR(0xF2000000, 0xBC068);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE40F0094, 0x50028);
    COMBAT_DRAW_PAIR(0xE1000000, 0);
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE4130094, 0xF0028);
    COMBAT_DRAW_PAIR(0xE1000000, 0x03000000);
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE4170094, 0x130028);
    COMBAT_DRAW_PAIR(0xE1000000, 0x03000000);
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE4190094, 0x170028);
    COMBAT_DRAW_PAIR(0xE1000000, 0x05000000);
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    if (D_801F0DE0.state == 0x2A) {
        func_000E4FE4(0x0218E9B4, 1, 2, 22, 16);
        D_8018F480 = 1;
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE40A407C, 0x6403C);
        COMBAT_DRAW_PAIR(0xE1000000, 0);
        COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE3001001, 0);
        COMBAT_DRAW_PAIR(0xFD100000, (u32)D_80220728);
        COMBAT_DRAW_PAIR(0xF5100000, 0x07080200);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF3000000, 0x0726F0AB);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5101800, 0x80200);
        COMBAT_DRAW_PAIR(0xF2000000, 0xBC030);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE4178078, 0xB8044);
        COMBAT_DRAW_PAIR(0xE1000000, 0);
        COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    } else {
        texture_s = 0;
        x_offset = 0;
        switch (D_801F105E.style) {
        case 2: break;
        case 0:
            texture_s = 12;
            break;
        case 1:
            texture_s = 24;
            x_offset = 1;
            break;
        }
        D_8018F480 = 1;
        COMBAT_DRAW_PAIR(0xE3001001, 0);
        COMBAT_DRAW_PAIR(0xFD100000, (u32) (((u32)D_801F105E.style * 0x4E0) + (u32)D_8021F888_165FC0));
        COMBAT_DRAW_PAIR(0xF5100000, 0x07080200);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF3000000, 0x0726F0AB);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5101800, 0x80200);
        COMBAT_DRAW_PAIR(0xF2000000, 0xBC030);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        DRAW_RECTANGLE(origin_x + 74, origin_y + 20, origin_x + 26, origin_y + 7);
        COMBAT_DRAW_PAIR(0xE1000000, 0);
        COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        func_000E4BE0(0x0218E9B4, 4, 1);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        DRAW_RECTANGLE(origin_x + offset_coordinate(x_offset, 19), origin_y + 19, origin_x + offset_coordinate(x_offset, 8), origin_y + 8);
        COMBAT_DRAW_PAIR(0xE1000000, (s32) (texture_s << 0x15));
        COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    if (D_801F0DE0.state != 0x2A) {
        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        D_8018F480 = 2;
        COMBAT_DRAW_PAIR(0xFD100000, (u32)D_8021F1D0);
        COMBAT_DRAW_PAIR(0xE8000000, 0);
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFD500000, (u32)D_8021F708_165FC0);
        COMBAT_DRAW_PAIR(0xF5500000, 0x07080200);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF3000000, 0x070BF400);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xF5480400, 0x80200);
        COMBAT_DRAW_PAIR(0xF2000000, 0x3C05C);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        DRAW_RECTANGLE(origin_x + 60, origin_y + 30, origin_x + 44, origin_y + 22);
        COMBAT_DRAW_PAIR(0xE1000000, 0x100);
        COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        if (D_80220C08 & 0x10) {
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            DRAW_RECTANGLE(origin_x + 66, origin_y + 30, origin_x + 62, origin_y + 22);
            COMBAT_DRAW_PAIR(0xE1000000, 0x200);
            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
    if (D_80220C08 & 0x10) {
        if (D_80220C08 == 31)
            D_80220C08 = 0;
        else
            D_80220C08++;
    } else {
        D_80220C08++;
    }
}
