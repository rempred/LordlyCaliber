#include "common/types.h"

void func_002B24F0(u32 *pixel, s32 width, s32 height)
{
    s32 half_width = width / 2;
    s32 half_height = height / 2;
    s32 x, y, inset;

    for (y = -half_height; y < height - half_height; y++) {
        for (x = -half_width; x < width - half_width; x++, pixel++) {
            u32 alpha = *pixel & 255;
            for (inset = 0; inset < 16; inset++) {
                if (half_height - inset < (y >= 0 ? y : -y) ||
                    half_width - inset < (x >= 0 ? x : -x)) {
                    if (inset * 16U < alpha)
                        alpha = inset * 16;
                    break;
                }
            }
            if (inset < 8)
                *pixel = (*pixel & ~255U) + alpha;
        }
    }
}
