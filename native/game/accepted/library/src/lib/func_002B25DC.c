#include "common/types.h"

void func_002B25DC(u32 *pixel, s32 width, s32 height, s32 radius_x, s32 radius_y,
                   s32 center_alpha, s32 max_alpha)
{
    s32 x, y;
    s32 left = -width / 2, top = -height / 2;
    s32 right = left + width, bottom = top + height;
    s32 alpha = 0;
    s32 squared_x = radius_x * radius_x;
    s32 squared_y = radius_y * radius_y;
    s32 product = radius_x * radius_y;
    float slope = 0.0f;

    for (y = top; y < bottom; y++) {
        for (x = left; x < right; x++) {
            if ((x == 0) & (y == 0))
                alpha = center_alpha;
            else if (x == 0)
                slope = 10000.0f;
            else if (y == 0)
                slope = 0.0f;
            else
                slope = (float)y / x;
            if ((x != 0) | (y != 0)) {
                float distance_squared = y * y + x * x;
                float edge_x = product /
                    __builtin_sqrtf(squared_y + squared_x * slope * slope);
                float edge_y = edge_x * slope;
                float edge_squared = edge_y * edge_y + edge_x * edge_x;
                distance_squared = edge_squared - distance_squared;
                if (distance_squared < 0.0f) {
                    alpha = 0;
                } else {
                    edge_squared = distance_squared / edge_squared;
                    alpha = edge_squared * center_alpha;
                }
            }
            if (alpha > max_alpha)
                alpha = max_alpha;
            *pixel = (alpha & 255) + (*pixel & ~255U);
            pixel++;
        }
    }
}
