/*
 * Convert an image between texture formats at the original dimensions.
 * Build a palette for indexed output, then pass each pixel from
 * func_00202A2C to func_002023A4.
 */
#include "common/types.h"

u32 func_00202A2C(u8 *, u8 *, u32, u32, u32, u32, u32, u32);
void func_002023A4(u8 *, u16 *, u32, u32, u32, u32, u32, u32, u32);

static inline u16 pack_color(u32 pixel)
{
    u32 color;
    color = ((pixel >> 16) & 0xf800) | ((pixel >> 13) & 0x7c0) | ((pixel >> 10) & 0x3e);
    if (pixel & 0xff) color |= 1;
    return color;
}

static inline void build_palette(u16 *palette, u32 format, u32 size,
                                 u8 *input, u8 *source_palette, u32 source_format,
                                 u32 source_size, u32 width, u32 height)
{
    u32 x, y, count, limit, index, pixel;
    u16 color;
    if (format == 2) {
        u8 *scan_input;
        u16 *scan_palette;
        scan_input = input;
        scan_palette = palette;
        limit = 16;
        if (size) limit = 256;
        count = 0;
        for (y = 0; y < height; y++) {
            for (x = 0; x < width; x++) {
                pixel = func_00202A2C(scan_input, source_palette, source_format,
                                      source_size, width, height, x, y);
                color = pack_color(pixel);
                for (index = 0; index < count; index++)
                    if (scan_palette[index] == color) break;
                if (index >= count) {
                    scan_palette[count++] = color;
                    if (count >= limit) return;
                }
            }
        }
    }
}

void func_00202E44(u8 *arg_output, u16 *arg_palette, u32 arg_format, u32 arg_size,
                   u8 *arg_input, u8 *source_palette, u32 source_format, u32 source_size,
                   u32 width, u32 height)
{
    u16 *palette;
    u32 format;
    u32 size;
    u8 *input;
    u8 *output;
    palette = arg_palette;
    format = arg_format;
    size = arg_size;
    input = arg_input;
    output = arg_output;
    build_palette(palette, format, size, input, source_palette, source_format, source_size, width, height);
    {
        u32 x, y;
        for (y = 0; y < height; y++) {
            for (x = 0; x < width; x++) {
                func_002023A4(output, palette, format, size, width, height, x, y,
                    func_00202A2C(input, source_palette, source_format, source_size,
                                  width, height, x, y));
            }
        }
    }
}
