#include "game/descriptor_15_indexed_pixels.h"

void func_001DE484(SizeCE *image, s32 left, s32 top, u8 *glyph)
{
    s32 x;
    s32 y;
    u8 *destination_pixels = (u8 *)(image + 1);
    for (y = 0; y < 14; y++) {
        for (x = 0; x < 11; x++) {
            s32 color = (u8)indexed_pixel(glyph, 0, 11, x, y);
            if (color != 0) {
                set_indexed_pixel(destination_pixels, image->unk0[3], image->w,
                                  left + x, top + y, (u8)(color - 0x80));
            }
        }
    }
}
