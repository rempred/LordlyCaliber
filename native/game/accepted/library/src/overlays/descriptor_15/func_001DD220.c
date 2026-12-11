#include "game/descriptor_15_image_scene.h"
#include "game/descriptor_15_palettes.h"
#include "common/bcopy.h"

extern u8 D_80190CF0[], D_80190CC0[];
void bzero(void *buffer, s32 bytes);

SizeCE *func_001DD220(s32 direct_color, s32 alternate)
{
    u8 format = 2, size = 1;
    u32 colors = 256;
    SizeCE *source, *image;

    if (direct_color) {
        format = 0;
        size = 2;
        colors = 0;
    }
    source = alternate ? D_801B8BDC->templates[1] : D_801B8BDC->templates[0];
    {
        s32 palette_bytes = colors * 2;
        s16 header_bytes = palette_bytes + sizeof(SizeCE);
        image = resource_alloc(func_001CE114(size, source->w, source->h) + header_bytes + palette_bytes);
    }
    image->unk0[0] = '6';
    image->unk0[1] = '4';
    image->unk0[2] = format;
    image->unk0[3] = size;
    image->w = source->w;
    image->h = source->h;
    if (colors != 0) {
        bzero(first_palette(image), 0x400);
        memcpy(first_palette(source), first_palette(image), 0x80);
        memcpy(D_80190CF0, first_palette(image) + 0x100, 8);
        memcpy(first_palette(source), second_palette(image), 0x80);
        memcpy(D_80190CC0, second_palette(image) + 0x100, 8);
        memcpy(source + 1, image + 1, func_001CE114(size, source->w, source->h));
    } else {
        func_001DC1CC(image, source, 0, 0);
    }
    return image;
}
