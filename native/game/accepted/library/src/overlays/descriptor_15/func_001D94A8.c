#include "game/descriptor_15_image_state.h"
#include "common/bcopy.h"

u32 func_001CE114(s32 size, u32 width, s32 height);
void *func_001CED40(s32 handle, s32 index);
void *resource_alloc(u32 size);
void *resource_free(void *pointer);

static inline SizeCE *expand_image(s32 index)
{
    SizeCE *source = func_001CED40(0x32BB3E, index);
    SizeCE *expanded = resource_alloc(func_001CE114(3, 32, 32) + 8);
    u16 *src = (u16 *)(source + 1);
    u32 *dst = (u32 *)(expanded + 1);
    s32 pixel;

    expanded->unk0[0] = '6';
    expanded->unk0[1] = '4';
    expanded->unk0[3] = 3;
    expanded->unk0[2] = 0;
    expanded->w = 32;
    expanded->h = 32;
    for (pixel = 0; pixel < 1024; pixel++) {
        u32 color = *src;
        u32 rgba = ((color & 0xF800) << 16) | ((color & 0x7C0) << 13) | ((color & 0x3E) << 10);
        if (color & 1) {
            rgba |= 255;
        }
        *dst++ = rgba;
        src++;
    }
    resource_free(source);
    return expanded;
}

void func_001D94A8(void)
{
    u32 bytes = func_001CE114(3, 32, 32);
    SizeCE *image;
    s32 plane;

    image = expand_image(4);
    memcpy(image + 1, D_801B8488 + 0x6000, bytes);
    memcpy(image + 1, D_801B8488 + 0x7000, bytes);
    memcpy(image + 1, D_801B8488 + 0x8000, bytes);
    resource_free(image);
    image = expand_image(1);
    memcpy(image + 1, D_801B8488 + 0x9000, bytes);
    resource_free(image);
    image = expand_image(2);
    memcpy(image + 1, D_801B8488 + 0xA000, bytes);
    resource_free(image);
    image = expand_image(3);
    memcpy(image + 1, D_801B8488 + 0xB000, bytes);
    resource_free(image);
    image = expand_image(0);
    memcpy(image + 1, D_801B8488 + 0x3000, bytes);
    memcpy(image + 1, D_801B8488 + 0x4000, bytes);
    memcpy(image + 1, D_801B8488 + 0x5000, bytes);
    resource_free(image);
    for (plane = 0; plane < 3; plane++) {
        memcpy(D_801B8488 + (plane + 6) * 0x1000, D_801B8488 + plane * 0x1000, bytes);
    }
}
