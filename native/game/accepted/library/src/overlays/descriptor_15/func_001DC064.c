#include "common/types.h"

u32 func_001CE070(s32 size, u32 width);

static inline u32 expand_color(u32 pixel)
{
    u32 color;
    color = ((pixel & 0xF800) << 16) | ((pixel & 0x7C0) << 13) | ((pixel & 0x3E) << 10);
    if (pixel & 1) return color | 0xFF;
    return color;
}

u32 func_001DC064(u8 *pixels, void *palette, s32 format, s32 size, s32 width,
                  s32 height, u32 x, s32 y)
{
    u16 *colors = (u16 *)palette;
    u32 row = func_001CE070(size, width) * y;
    u32 color = 0;

    u8 index;
    switch (format) {
    case 0:
        switch (size) {
        case 2: color = expand_color(*(u16 *)(pixels + (x * 2 + row))); break;
        case 3: color = *(u32 *)(pixels + (x * 4 + row)); break;
        }
        break;
    case 2:
        switch (size) {
        case 0:
            index = pixels[row + (x >> 1)];
            index = (x & 1) ? (index & 15) : (index >> 4);
            color = expand_color(colors[index]);
            break;
        case 1:
            color = expand_color(colors[pixels[row + x]]);
            break;
        }
        break;
    }
    return color;
}
