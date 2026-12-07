#include "common/types.h"

extern void memcpy_aligned(void *dst, void *src, s32 bytes);

void func_002B21B4(s16 left, s16 top, s16 right, s16 bottom, s16 *pixels, s16 *destination)
{
    s16 width = right - left;
    s16 row;
    s32 index;
    s16 *output = destination;
    s32 pixel_count = 320;
    index = 0;
    pixel_count *= 240;
    for (; index < pixel_count; index++) {
        s32 pixel = pixels[index];
        pixels[index] = pixel | 1;
    }
    pixels += top * 320;
    for (row = 0; row < bottom - top; row++) {
        memcpy_aligned(output, pixels + left, width * 2);
        output += width;
        pixels += 320;
    }
}
