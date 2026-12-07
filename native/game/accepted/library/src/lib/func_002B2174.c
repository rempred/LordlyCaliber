#include "common/types.h"

void func_002B2174(s16 *pixels, s32 width, s32 height)
{
    s32 count = width * height;
    s32 index;

    for (index = 0; index < count; index++, pixels++) {
        s32 value = *pixels;
        *pixels = value | 1;
    }
}
