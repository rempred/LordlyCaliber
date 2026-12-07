#include "common/types.h"

extern u8 *D_801D06F4;
extern int D_801CEAB0;

void func_001F3AE8(s16 *position, float *red, float *green, float *blue)
{
    int first_component = position[0x1C / sizeof(s16)];
    int second_component = position[0x20 / sizeof(s16)];
    float height = second_component + first_component + 190;
    u8 *colors = D_801D06F4 + D_801CEAB0 * 6;
    float distance;

    if (height < 0.0f) height = 0.0f;
    else if (380.0f < height) height = 380.0f;
    distance = 380.0f - height;
    *red = distance * (colors[3] - (float)colors[0]) / 380.0f + colors[0];
    *green = distance * (colors[4] - (float)colors[1]) / 380.0f + colors[1];
    *blue = distance * (colors[5] - (float)colors[2]) / 380.0f + colors[2];
}
