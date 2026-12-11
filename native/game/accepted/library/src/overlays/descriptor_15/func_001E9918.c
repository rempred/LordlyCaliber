#include "game/descriptor_15_image_slots.h"
#include "game/loader_2447a0_texture.h"

extern CombatDrawCommand D_801B9770[], D_801B97D8[];
u32 func_001CE070(s32 format, u32 width);
u32 func_001CE0C4(s32 format, u32 width);
void func_001CE174(void *image, u32 textureMemory, u32 tile,
                   int type, int format, int width, int height,
                   int x0, int y0, int x1, int y1, u32 palette,
                   u32 cms, u32 cmt, u32 masks, u32 maskt,
                   u32 shifts, u32 shiftt);

static inline void draw_one(s32 index, s32 alpha)
{
    SizeCE *image;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B9770);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | alpha);
    image = D_801BA5E0[index];
    func_001CEE8C(image, 0, 0, image->w, image->h, 0, 0);
}

void func_001E9918(s32 first, s32 second, s32 alpha, s32 blend)
{
    SizeCE *first_image, *second_image;
    s32 width, height, rows, row;
    if (first < 0) {
        draw_one(second, alpha);
        return;
    }
    if (second < 0) {
        draw_one(first, alpha);
        return;
    }
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B97D8);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | (u8)blend);
    COMBAT_DRAW_PAIR(0xFB000000, 0xFFFFFF00 | (u8)alpha);
    first_image = D_801BA5E0[first];
    second_image = D_801BA5E0[second];
    width = first_image->w;
    height = first_image->h;
    rows = 0x800 / (s32)func_001CE070(first_image->unk0[3], width);
    for (row = 0; row < height; row += rows) {
        s32 count = rows;
        if (height - row < count) count = height - row;
        func_001CE174(first_image + 1, 0, 0, first_image->unk0[2], first_image->unk0[3],
                     func_001CE0C4(first_image->unk0[3], first_image->w), first_image->h, 0, row,
                     func_001CE0C4(first_image->unk0[3], width) - 1, row + count - 1,
                     0, 0, 0, 0, 0, 0, 0);
        func_001CE174(second_image + 1, 256, 1, second_image->unk0[2], second_image->unk0[3],
                     func_001CE0C4(second_image->unk0[3], second_image->w), second_image->h, 0, row,
                     func_001CE0C4(second_image->unk0[3], width) - 1, row + count - 1,
                     0, 0, 0, 0, 0, 0, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        DRAW_STRIP(0, row * 4, width * 4, (row + count) * 4, 0, row);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}
