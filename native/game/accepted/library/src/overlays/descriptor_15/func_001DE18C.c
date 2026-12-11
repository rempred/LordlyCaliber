#include "game/descriptor_15_image_scene.h"
#include "game/descriptor_15_palettes.h"
#include "game/descriptor_15_indexed_pixels.h"
#include "common/bcopy.h"

void func_001DE18C(Descriptor15ImageEntry *entry, s32 index)
{
    SizeCE *source;
    SizeCE *image;
    s32 left;
    s32 top;
    u8 *input_pixels;
    u8 *destination_pixels;
    s32 x;
    s32 y;
    u8 *palette;

    source = func_001CED40(0x39A1B0, index + 11);
    image = entry->image;
    input_pixels = (u8 *)(source + 1);
    destination_pixels = (u8 *)(image + 1);
    left = (entry->right - entry->left - source->w) / 2 + entry->x - 2;
    top = entry->y - 20;
    for (y = 0; y < source->h; y++) {
        for (x = 0; x < source->w; x++) {
            s32 color = (u8)indexed_pixel(input_pixels, source->unk0[3], source->w, x, y);
            if (color != 0) {
                set_indexed_pixel(destination_pixels, image->unk0[3], image->w,
                                  x + left, y + top, color + 0x90);
            }
        }
    }
    palette = first_palette(source);
    memcpy(palette, first_palette(image) + 0x120, 16);
    palette = first_palette(source) + 16;
    memcpy(palette, second_palette(image) + 0x120, 16);
    resource_free(source);
}
