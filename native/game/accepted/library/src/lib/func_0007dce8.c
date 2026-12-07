#include "game/cold_boot_loader_79730.h"

extern const double D_801A8190, D_801A8198;

void func_0007dce8(u16 *dst, const u16 *src)
{
    float red, green, blue;
    u16 r, g, b;

    red = (float)((*dst >> 11) & 31);
    green = (float)((*dst >> 6) & 31);
    blue = (float)((*dst >> 1) & 31);

    red = red * D_801A8190 + (float)((*src >> 11) & 31) * D_801A8198;
    green = green * D_801A8190 + (float)((*src >> 6) & 31) * D_801A8198;
    blue = blue * D_801A8190 + (float)((*src >> 1) & 31) * D_801A8198;

    r = (u32)red;
    g = (u32)green;
    b = (u32)blue;
    *dst = ((r & 31) << 11) | ((g & 31) << 6) | ((b & 31) << 1) | 1;
}
