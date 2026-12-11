#include "game/army_org.h"

void func_000c5630(void)
{
    s32 bank;
    u32 index;
    u16 *warm = *(u16 **)(g_army_org_workspace + 0x48);
    u16 *dark = *(u16 **)(g_army_org_workspace + 0x4C);
    u16 *source;

    for (bank = 0; (u32)bank < 3; bank++) {
        if (bank == 1) goto second_palette;
        if (bank != 0) goto third_palette;
        source = *(u16 **)(g_army_org_workspace + 0x24);
        goto convert;
second_palette:
        source = *(u16 **)(g_army_org_workspace + 0x28);
        goto convert;
third_palette:
        source = *(u16 **)(g_army_org_workspace + 0x20);
convert:
        for (index = 0; index < 256; index++) {
            u16 pixel = *source++;
            u16 first, second;
            if (!(pixel & 1) || !(pixel & 0xFFFE)) {
                first = second = pixel;
            } else {
                u32 bits = pixel & 0xFFFF;
                float light = (float)(s32)(bits >> 11) * 0.59f +
                    (float)(s32)((bits >> 6) & 31) * 0.3f +
                    (float)(s32)((bits >> 1) & 31) * 0.11f + 0.5f;
                u16 red, green, blue;
                if (light > 31.0f) light = 31.0f;
                red = (u32)light;
                green = (u32)light;
                blue = (u32)(light * 0.8f);
                first = (red << 11) | (green << 6) | (blue << 1) | (pixel & 1);
                red = (u32)(light * 0.5f);
                second = (red << 11) | (red << 6) | (red << 1) | (pixel & 1);
            }
            *warm++ = first;
            *dark++ = second;
        }
    }
}
