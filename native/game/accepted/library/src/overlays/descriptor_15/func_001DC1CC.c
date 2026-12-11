#include "game/descriptor_15_palettes.h"

u32 func_001CE070(s32 size, u32 width);

u32 func_001DC064(u8 *pixels, void *palette, s32 format, s32 size, s32 width,
                  s32 height, u32 x, s32 y);

static inline u16 pack_color(u32 color)
{
    return ((color >> 16) & 0xF800) | ((color >> 13) & 0x7C0)
         | ((color >> 10) & 0x3E) | 1;
}

static inline u32 find_color(u16 *palette, u32 count, u32 color)
{
    u32 index;
    u16 packed = pack_color(color);
    for (index = 0; index < count; index++) {
        if (palette[index] == packed) {
            break;
        }
    }
    return index;
}

static inline void write_pixel(void *pixels, void *palette, s32 format, s32 size, s32 width,
                               u32 column, s32 y, u32 color)
{
    u8 *output = pixels;
    u16 *colors = palette;
    u32 row = func_001CE070(size, width) * y;
    switch (format) {
    case 0:
        switch (size) {
        case 2: {
            u16 *destination = (u16 *)(output + (column * 2 + row));

            /* KMC barrier: finish computing the destination before packing the color. */
            do {
                *destination = pack_color(color);
            } while (0);
            break;
        }
        case 3:
            *(u32 *)(output + (column * 4 + row)) = color;
            break;
        }
        break;
    case 2:
        switch (size) {
        case 0: {
            u32 index = find_color(colors, 16, color);
            u32 original = output[row + (column >> 1)];
            u32 nibble;
            if (column & 1) {
                nibble = index & 15;
                original &= 0xF0;
            } else {
                original &= 15;
                nibble = index << 4;
            }
            original |= nibble;
            output[row + (column >> 1)] = original;
            break;
        }
        case 1:
            output[row + column] = find_color(colors, 256, color);
            break;
        }
        break;
    }
}

void func_001DC1CC(SizeCE *destination, SizeCE *source, s32 left, s32 top)
{
    u8 *input = (u8 *)(source + 1);
    u8 *output = (u8 *)(destination + 1);
    u16 *input_palette = (u16 *)first_palette(source);
    u16 *output_palette = (u16 *)first_palette(destination);
    s32 x, y;

    for (y = 0; y < source->h; y++) {
        for (x = 0; x < source->w; x++) {
            u32 color = func_001DC064(input, input_palette, source->unk0[2], source->unk0[3],
                                      source->w, source->h, x, y);
            if (color & 0xFF) {
                write_pixel(output, output_palette, destination->unk0[2], destination->unk0[3],
                            destination->w, left + x, top + y, color);
            }
        }
    }
}
