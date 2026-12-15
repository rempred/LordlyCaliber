/*
 * Write an RGBA color to one pixel in a padded texture row.
 * Pack direct color, find a palette index or derive intensity and alpha
 * according to the destination format and size.
 */
#include "game/image_pixel_write.h"

static inline u32 row_bytes(u32 size, u32 width)
{
    if (size == 3) {
        return ((width + 3) >> 2) * 16;
    }
    if (size == 2) {
        return ((width + 3) >> 2) * 8;
    }
    if (size == 1) {
        return ((width + 7) >> 3) * 8;
    }
    if (size == 0) {
        return ((width + 15) >> 4) * 8;
    }
    return ((width + 31) >> 5) * 8;
}

#define RGB555(color) (((color) >> 16 & 0xF800) | ((color) >> 13 & 0x7C0) | ((color) >> 10 & 0x3E))

static inline double intensity(u32 color)
{
    return (s32)(color >> 24) * 0.299 + (s32)((color >> 16) & 255) * 0.587
         + (s32)((color >> 8) & 255) * 0.114 + 0.5;
}

static inline void put_nibble(u8 *dst, u32 row_offset, u32 x, u32 value)
{
    u32 previous = dst[row_offset + x / 2];
    if (x & 1) previous = (previous & 0xF0) | (value & 0xF);
    else previous = (previous & 0xF) | (value << 4);
    dst[row_offset + x / 2] = previous;
}

void func_002023A4(u8 *img, u16 *palette, u32 format, u32 size, u32 width, u32 height,
                   u32 x, u32 y, u32 color)
{
    u32 row_offset = row_bytes(size, width) * y;

    switch (format) {
    case 0: /* RGBA */
        switch (size) {
        case 2: {
            u16 *pixel = (u16 *)(img + (x * 2 + row_offset));
            u32 packed = RGB555(color);
            if (color & 255) *pixel = packed | 1;
            else *pixel = packed;
            break;
        }
        case 3:
            *(u32 *)(img + (x * 4 + row_offset)) = color;
            break;
        }
        break;
    case 2: /* Color index */
        switch (size) {
        case 0: {
            u32 value;
            u32 packed = RGB555(color);
            if (color & 255) packed |= 1;
            for (value = 0; value < 16; value++)
                if (palette[value] == (u16)packed) break;
            put_nibble(img, row_offset, x, value);
            break;
        }
        case 1: {
            u32 value;
            u32 packed = RGB555(color);
            if (color & 255) packed |= 1;
            for (value = 0; value < 256; value++)
                if (palette[value] == (u16)packed) break;
            img[row_offset + x] = value;
            break;
        }
        }
        break;
    case 3: /* Intensity and alpha */
        switch (size) {
        case 0: {
            u32 value, previous;
            u32 packed = ((u32)intensity(color) >> 4) & 14;
            value = packed | 1;
            if (!(color & 255)) value = packed;
            previous = img[row_offset + x / 2];
            if (x & 1) previous = (previous & 0xF0) | value;
            else previous = (previous & 0xF) | (value << 4);
            img[row_offset + x / 2] = previous;
            break;
        }
        case 1: {
            u8 *dst = img + (row_offset + x);
            u32 value = (u32)intensity(color);
            *dst = (value & 0xF0) | ((color & 255) >> 4);
            break;
        }
        case 2: {
            u16 *dst = (u16 *)(img + (x * 2 + row_offset));
            u8 value = (u32)intensity(color);
            *dst = (value << 8) | (u8)color;
            break;
        }
        }
        break;
    case 4: /* Intensity */
        switch (size) {
        case 0: {
            u32 value = (u32)intensity(color);
            u32 previous = img[row_offset + x / 2];
            value = (value & 255) >> 4;
            if (x & 1) previous = (previous & 0xF0) | value;
            else previous = (previous & 0xF) | (value << 4);
            img[row_offset + x / 2] = previous;
            break;
        }
        case 1: {
            u8 *dst = img + (row_offset + x);
            u32 value = (u32)intensity(color);
            *dst = value;
            break;
        }
        }
        break;
    }
}
