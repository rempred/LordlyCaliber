#include "game/descriptor_15_image_scene.h"
#include "game/descriptor_15_palettes.h"
#include "game/descriptor_15_indexed_pixels.h"
#include "common/bcopy.h"

static inline void write_palette_index(u8 *data, u8 size, u16 width, u32 x, u32 y, u32 index)
{
    u32 color = index;
    u8 *pixels = data;
    u32 row = func_001CE070(size, width) * y;

    switch (size) {
    case 0: {
        u32 value = pixels[row + (x >> 1)];
        u32 nibble;
        if (x & 1) {
            value &= 0xF0;
            nibble = color & 15;
        } else {
            value &= 15;
            nibble = color << 4;
        }
        value |= nibble;
        pixels[row + (x >> 1)] = value;
        break;
    }
    case 1:
        pixels[row + x] = color;
        break;
    }
}

void func_001DDCA4(Descriptor15ImageEntry *entry)
{
    s32 x;
    s32 y;
    s32 top;
    s32 bottom;
    s32 right;
    s32 left;
    SizeCE *source;
    SizeCE *image;
    u8 *input_pixels;
    u8 *pixels;
    u8 *palette;

    source = func_001CED40(0x39A1B0, 10);
    image = entry->image;
    input_pixels = (u8 *)(source + 1);
    pixels = (u8 *)(image + 1);
    top = entry->top;
    bottom = entry->bottom;
    left = entry->left;
    right = entry->right;
    for (y = 0; y < source->h; y++) {
        for (x = 0; x < source->w; x++) {
            s32 color = (u8)indexed_pixel(input_pixels, source->unk0[3], source->w, x, y);
            if (color != 0) {
                u8 index = color + 0x88;
                write_palette_index(pixels, image->unk0[3], image->w, x + left, y + top, index);
                write_palette_index(pixels, image->unk0[3], image->w, right - x, y + top, index);
                write_palette_index(pixels, image->unk0[3], image->w, x + left, bottom - y, index);
                write_palette_index(pixels, image->unk0[3], image->w, right - x, bottom - y, index);
            }
        }
    }
    palette = first_palette(source);
    memcpy(palette, first_palette(image) + 0x110, 16);
    palette = first_palette(source) + 16;
    memcpy(palette, second_palette(image) + 0x110, 16);
    resource_free(source);
}
