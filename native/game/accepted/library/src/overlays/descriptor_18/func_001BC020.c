#include "overlays/descriptor_18_layered_image.h"
#include "game/scenario_panel_rect.h"

typedef struct {
    u16 mask;
    s16 x, y, width, height;
    u8 image1, image2;
} ImagePiece;
extern u8 D_801936E0;
extern u8 *D_8022A260[];
extern ImagePiece D_80229F00[];

#define IMAGE_MAX(a, b) ((a) > (b) ? (a) : (b))
#define IMAGE_MIN(a, b) ((a) < (b) ? (a) : (b))

#define TILE_LAST_WORD(w, h) IMAGE_MIN(((((w) * (h) + 1) >> 1) - 1), 2047)
#define TILE_WORDS_PER_LINE(w) IMAGE_MAX(1, (w) / 8)
#define TILE_DXT(w) ((2047 + TILE_WORDS_PER_LINE(w)) / TILE_WORDS_PER_LINE(w))

void func_001BC020(LayeredImage *record) {
    s32 left, top;
    s32 row;
    u32 slot, piece_index;
    if (D_801936E0 == 2) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFCFF97FF, 0xFF2CFE7F);
        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        COMBAT_DRAW_PAIR(0xFD100000, (u32)D_8022A260[0]);
        COMBAT_DRAW_PAIR(0xE8000000, 0);
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xFA000000, -0x80);
        left = record->x - 36;
        top = record->y - 36;
        for (row = 0; row < 72; row += 24) {
            COMBAT_DRAW_PAIR(0xFD500000, (u32)(D_8022A260[1] + row * 40));
            COMBAT_DRAW_PAIR(0xF5500000, 0x07014070);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x071DF19A);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5400A00, 0x14070);
            COMBAT_DRAW_PAIR(0xF2000000, 0x13C05C);
            PANEL_RECT(left, top + row, left + 72, top + row + 24, 0, 0);
        }
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF279);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_8022A260[2]);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    left = record->x - 32;
    top = record->y - 32;
    COMBAT_DRAW_PAIR(0xFD500000, (u32)D_8022A260[3]);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07094260);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF100);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5481000, 0x94260);
    COMBAT_DRAW_PAIR(0xF2000000, 0xFC07C);
    PANEL_RECT(left, top, left + 64, top + 32, 0, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(D_8022A260[3] + 0x800));
    COMBAT_DRAW_PAIR(0xF5500000, 0x07094260);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF100);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5481000, 0x94260);
    COMBAT_DRAW_PAIR(0xF2000000, 0xFC07C);
    PANEL_RECT(left, top + 32, left + 64, top + 64, 0, 0);
    for (slot = 0; slot < 16; slot++) {
        u8 *image;
        if (!record->slots[slot].mask) continue;
        for (piece_index = 0; piece_index < 13; piece_index++)
            if (record->slots[slot].mask & D_80229F00[piece_index].mask) break;
        if (piece_index >= 13) for (;;) {}
        image = 0;
        switch (record->slots[slot].frame) {
        case 1: image = D_8022A260[D_80229F00[piece_index].image1]; break;
        case 2: image = D_8022A260[D_80229F00[piece_index].image2]; break;
        }
        if (image) {
            COMBAT_DRAW_PAIR(0xFD500000, (u32)image);
            COMBAT_DRAW_PAIR(0xF5500000, 0x07094250);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x07000000 |
                COMBAT_DRAW_FIELD(TILE_LAST_WORD(D_80229F00[piece_index].width, D_80229F00[piece_index].height), 12, 12) |
                COMBAT_DRAW_FIELD(TILE_DXT(D_80229F00[piece_index].width), 0, 12));
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5480000 | ((((D_80229F00[piece_index].width + 7) >> 3) & 0x1FF) << 9), 0x94250);
            COMBAT_DRAW_PAIR(0xF2000000, (((D_80229F00[piece_index].width - 1) * 4 & 0xFFF) << 12) |
                                         ((D_80229F00[piece_index].height - 1) * 4 & 0xFFF));
            PANEL_RECT(left + D_80229F00[piece_index].x, top + D_80229F00[piece_index].y, left + D_80229F00[piece_index].x + D_80229F00[piece_index].width, top + D_80229F00[piece_index].y + D_80229F00[piece_index].height, 0, 0);
        }
    }
    left = record->x - 21;
    top = record->y + 16;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)(D_8022A260[32] + record->frame * 32));
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)D_8022A260[33]);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07090260);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x070BF2AB);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400600, 0x90260);
    COMBAT_DRAW_PAIR(0xF2000000, 0xBC03C);
    PANEL_RECT(left, top, left + 40, top + 16, 0, 0);
}
