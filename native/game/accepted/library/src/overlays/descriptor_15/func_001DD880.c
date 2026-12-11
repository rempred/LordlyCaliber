#include "game/descriptor_15_indexed_pixels.h"

s32 rand(void);

void func_001DD880(SizeCE *destination, SizeCE *source, s32 left, s32 top)
{
    s32 source_x;
    s32 source_y;
    u8 *source_pixels;
    u8 *destination_pixels;
    s32 x;
    s32 y;

    source_x = (rand() % 2) * 11;
    source_pixels = (u8 *)(source + 1);
    destination_pixels = (u8 *)(destination + 1);
    source_y = (rand() % 8) * 8;
    for (y = 0; y < 8; y++) {
        for (x = 0; x < 11; x++) {
            s32 color = (u8)indexed_pixel(source_pixels, source->unk0[3], source->w,
                                          x + source_x, y + source_y);
            if (color != 0) {
                set_indexed_pixel(destination_pixels, destination->unk0[3], destination->w,
                                  x + left, y + top, color + 0x98);
            }
        }
    }
}
