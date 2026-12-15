/*
 * Collect distinct RGBA5551 colors in image scan order.
 * Read pixels with func_00202A2C and stop when the requested
 * 16-entry or 256-entry palette fills.
 */
#include "common/types.h"

extern u32 func_00202A2C(u8 *, u8 *, u32, u32, u32, u32, u32, u32);

static __inline__ u16 pack_rgba(u32 rgba)
{
    u32 entry = ((rgba >> 16) & 0xF800) | ((rgba >> 13) & 0x7C0) | ((rgba >> 10) & 0x3E);
    if (rgba & 255) entry |= 1;
    return entry;
}

void func_00202CE8(u16 *colors, int large_palette, u8 *image, u8 *palette,
                   u32 format, u32 size, u32 width, u32 height)
{
    u8 *source_image = image;
    u16 *palette_entries = colors;
    u32 count;
    u32 limit = large_palette ? 256 : 16;
    u32 x, y, index;
    u32 rgba;
    u32 entry;

    count = 0;
    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x++) {
            rgba = func_00202A2C(source_image, palette, format, size, width, height, x, y);
            entry = pack_rgba(rgba);
            for (index = 0; index < count; index++) {
                if (palette_entries[index] == (u16)entry) break;
            }
            if (index < count) continue;
            palette_entries[count++] = entry;
            if (count >= limit) return;
        }
    }
}
