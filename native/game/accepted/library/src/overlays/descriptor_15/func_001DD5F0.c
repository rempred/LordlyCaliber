#include "game/descriptor_15_image_scene.h"
#include "game/descriptor_15_palettes.h"
#include "game/descriptor_15_indexed_pixels.h"
#include "common/bcopy.h"

static inline u8 read_index(void *data, u8 size, u16 width, u32 x, u32 y)
{
    u8 *pixels = data;
    u32 row = func_001CE070(size, width) * y;
    u8 color = 0;

    switch (size) {
    case 0:
        color = pixels[row + (x >> 1)];
        if (x & 1) {
            color &= 15;
        } else {
            color >>= 4;
        }
        break;
    case 1:
        color = pixels[row + x];
        break;
    }
    return color;
}

static inline void write_mirrored_index(void *data, u8 size, u16 width,
                                        u32 x, u32 y, u32 index)
{
    s32 color = (u8)index;
    u8 *pixels = data;
    u32 row = func_001CE070(size, width) * y;

    switch (size) {
    case 0: {
        u32 value = pixels[row + (x >> 1)];
        u8 packed;
        if (x & 1) {
            packed = (value & 0xF0) | (color & 15);
        } else {
            packed = (value & 15) | (index << 4);
        }
        pixels[row + (x >> 1)] = packed;
        break;
    }
    case 1:
        pixels[row + x] = color;
        break;
    }
}

void func_001DD5F0(void)
{
    SizeCE *loaded = func_001CED40(0x39A1B0, 6);
    SizeCE *image;
    SizeCE *source;
    u32 x, y;
    u8 *palette;

    D_801B8BDC->templates[0] = loaded;
    if (loaded != 0) {
        D_801B8BDC->images[14] = loaded;
    }
    source = D_801B8BDC->templates[0];
    image = resource_alloc(func_001CE114(source->unk0[3], source->w, source->h) + 0x208);
    memcpy(source, image, sizeof(SizeCE));
    for (y = 0; y < source->h; y++) {
        for (x = 0; x < source->w; x++) {
            u32 sample;

            sample = read_index(source + 1, image->unk0[3], source->w, x, y);
            if (sample != 0) {
                u32 mirrored = (image->w - x) - 1;
                write_mirrored_index(image + 1, image->unk0[3], image->w, mirrored, y,
                                     sample);
            }
        }
    }
    palette = first_palette(source);
    memcpy(palette, first_palette(image), 0x200);
    D_801B8BDC->templates[1] = image;
    if (image != 0) {
        D_801B8BDC->images[15] = image;
    }
}
