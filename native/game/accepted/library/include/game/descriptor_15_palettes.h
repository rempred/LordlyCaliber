#ifndef OB64_DESCRIPTOR_15_PALETTES_H
#define OB64_DESCRIPTOR_15_PALETTES_H

#include "game/descriptor_15_image.h"
u32 campaign_image_pixel_bytes(s32 size, u32 width, s32 height);

static inline u8 *first_palette(SizeCE *image)
{
    if (image->unk0[2] == 2) {
        return (u8 *)image + (campaign_image_pixel_bytes(image->unk0[3], image->w, image->h) + 8);
    }
    return 0;
}

static inline u8 *second_palette(SizeCE *image)
{
    if (*(u16 *)&image->unk0[2] == 0x201) {
        u32 bytes = campaign_image_pixel_bytes(image->unk0[3], image->w, image->h);
        return (u8 *)(bytes + (u32)image) + 0x208;
    }
    return 0;
}
#endif
