#include "game/descriptor_15_image_scene.h"
#include "game/descriptor_15_palettes.h"
#include "common/bcopy.h"

extern u8 D_80190CF0[], D_80190CC0[], D_801B8BF0[];
void bzero(void *buffer, s32 bytes);

SizeCE *func_001DD48C(void)
{
    s32 format = 2;
    u32 bytes = func_001CE114(1, 144, 112);
    SizeCE *image = resource_alloc(bytes + 0x408);
    image->unk0[0] = '6';
    image->unk0[1] = '4';
    image->unk0[2] = format;
    image->unk0[3] = 1;
    image->w = 144;
    image->h = 112;
    bzero(image + 1, bytes + 0x600);
    memcpy(D_80190CF0, first_palette(image) + 0x100, 8);
    memcpy(D_80190CC0, second_palette(image) + 0x100, 8);
    memcpy(D_801B8BF0, first_palette(image) + 0x140, 48);
    *(u16 *)(second_palette(image) + 0x106) = 0xE7AF;
    return image;
}
