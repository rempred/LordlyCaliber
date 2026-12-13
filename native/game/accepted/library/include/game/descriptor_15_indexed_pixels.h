#ifndef OB64_DESCRIPTOR_15_INDEXED_PIXELS_H
#define OB64_DESCRIPTOR_15_INDEXED_PIXELS_H

#include "game/descriptor_15_image.h"

u32 campaign_image_row_bytes(s32 size, u32 width);

static inline u32 indexed_pixel(void *data, u8 size, u16 width, u32 x, u32 y)
{
    u8 *pixels = data;
    u32 row = campaign_image_row_bytes(size, width) * y;
    u32 color = 0;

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

static inline void set_indexed_pixel(void *data, u8 size, u16 width, u32 x, u32 y, u8 index)
{
    u32 color = index;
    u8 *pixels = data;
    u32 row = campaign_image_row_bytes(size, width) * y;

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

#endif
