#include "game/class_sprite.h"

typedef float f32;
void *resource_free(void *resource);
extern u8 * volatile g_army_org_workspace;

void army_org_load_class_sprite(s32 resource_index, s32 grayscale)
{
    u16 *loaded_pixels;
    u16 *pixels;
    u8 *data;
    u8 *early_data;
    u16 active_index;
    void *resource;
    u32 index;

    early_data = g_army_org_workspace;
    active_index = *(u16 *)(early_data + 0x24EC);
    resource = *(void **)(early_data + (active_index * 4) + 0x68);
    if (resource != 0) {
        resource_free(resource);
        early_data = g_army_org_workspace;
        active_index = *(u16 *)(early_data + 0x24EC);
        *(void **)(early_data + (active_index * 4) + 0x68) = 0;
    }

    resource = class_load_sprite(resource_index & 0xFF, *(u8 *)0x801939D3, &loaded_pixels);
    data = g_army_org_workspace;
    active_index = *(u16 *)(data + 0x24EC);
    *(void **)(data + (active_index * 4) + 0x68) = resource;
    active_index = *(u16 *)(data + 0x24EC);
    *(u16 **)(data + (active_index * 4) + 0x70) = loaded_pixels;

    if ((grayscale & 0xFF) != 0) {
        pixels = loaded_pixels;
        for (index = 0; index < 80; index++, pixels++) {
            u16 pixel = *pixels;
            u32 packed = pixel & 0xFFFF;
            f32 intensity;
            u32 first_channel;
            u32 red;
            u32 green;
            u32 blue;

            intensity = ((f32)(s32)(packed >> 11) * 0.59f)
                + ((f32)(s32)((packed >> 6) & 0x1F) * 0.3f)
                + ((f32)(s32)((packed >> 1) & 0x1F) * 0.11f)
                + 0.5f;
            if (31.0f < intensity) {
                intensity = 31.0f;
            }
            first_channel = (u32)intensity;
            red = first_channel;
            green = (u32)intensity;
            blue = (u32)(intensity * 0.8f);
            *pixels = (red << 11) | (green << 6) | (blue << 1) | (pixel & 1);
        }
    }
}
