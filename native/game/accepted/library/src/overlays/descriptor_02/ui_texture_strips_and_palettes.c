/*
 * Load whole textures or horizontal strips for map and dialogue drawing.
 * Use OverlayTexture dimensions and texel size to locate pixels and the
 * palette that follows them.
 */
#include "game/boot_command_stream.h"
#include "game/combat_draw_commands.h"
#include "game/ovl02_texture.h"

extern u8 D_8018F480;

static unsigned int func_000E5938(OverlayTexture *image);

u8 *func_000E4BE0(u32 resource, s32 group, s32 index)
{
    OverlayTexture *image = boot_command_stream_dispatch(resource, group, -3, index);

    func_000E5170(image->texel_size, image->pixels, ((const s32 *)D_8019E1B0)[image->format],
                  image->width, image->height, 0, 0, 0, 0);
    func_000E5780((u8 *)image);
    return (u8 *)image;
}

void func_000E4C54(u32 resource, s32 group, s32 index)
{
    OverlayTexture *image = boot_command_stream_dispatch(resource, group, -3, index);
    u16 width = image->width;
    u16 height = image->height;
    u16 span;
    u8 mask_s;
    u8 mask_t;

    {
        u32 limit = width;
        mask_s = 0;
        span = 1;
        while (span < limit) {
            mask_s++;
            span <<= 1;
        }
    }
    {
        u32 limit = height;
        mask_t = 0;
        span = 1;
        while (span < limit) {
            mask_t++;
            span <<= 1;
        }
    }
    func_000E5170(image->texel_size, image->pixels, ((const s32 *)D_8019E1B0)[image->format],
                  width, height, mask_s, mask_t, 0, 0);
    func_000E5780((u8 *)image);
}

void func_000E4D24(u32 resource, s32 group, s32 index)
{
    OverlayTexture *image = boot_command_stream_dispatch(resource, group, -3, index);
    u16 width = image->width;
    u16 span;
    u8 mask_s;

    TEXTURE_DIMENSION_MASK(mask_s, span, width);

    func_000E5170(image->texel_size, image->pixels, ((const s32 *)D_8019E1B0)[image->format],
                  width, image->height, mask_s, 0, 0, 2);
    func_000E5780((u8 *)image);
}

void func_000E4DC8(u32 resource, s32 group, s32 index)
{
    OverlayTexture *image = boot_command_stream_dispatch(resource, group, -3, index);
    u16 width = image->width;
    u16 height = image->height;
    u16 span;
    u8 mask_s;
    u8 mask_t;

    {
        u32 limit = width;
        mask_s = 0;
        span = 1;
        while (span < limit) {
            mask_s++;
            span <<= 1;
        }
    }
    {
        u32 limit = height;
        mask_t = 0;
        span = 1;
        while (span < limit) {
            mask_t++;
            span <<= 1;
        }
    }
    func_000E5170(image->texel_size, image->pixels, ((const s32 *)D_8019E1B0)[image->format],
                  width, height, mask_s, mask_t, 1, 1);
    func_000E5780((u8 *)image);
}

void func_000E4E9C(u32 resource, s32 group, s32 index)
{
    OverlayTexture *image = boot_command_stream_dispatch(resource, group, -3, index);
    u16 width = image->width;
    u16 span;
    u8 mask_s;

    TEXTURE_DIMENSION_MASK(mask_s, span, width);

    func_000E5170(image->texel_size, image->pixels, ((const s32 *)D_8019E1B0)[image->format],
                  width, image->height, mask_s, 0, 1, 0);
    func_000E5780((u8 *)image);
}

void func_000E4F40(u32 resource, s32 group, s32 index)
{
    OverlayTexture *image = boot_command_stream_dispatch(resource, group, -3, index);
    u16 height = image->height;
    u16 span;
    u8 mask_t;

    TEXTURE_DIMENSION_MASK(mask_t, span, height);

    func_000E5170(image->texel_size, image->pixels, ((const s32 *)D_8019E1B0)[image->format],
                  image->width, height, 0, mask_t, 0, 1);
    func_000E5780((u8 *)image);
}

u32 func_000E4FE4(u32 resource, s32 group, s32 index, u16 strip, u16 strip_height)
{
    s32 height = strip_height;
    OverlayTexture *image = boot_command_stream_dispatch(resource, group, -3, index);
    u8 size = image->texel_size;
    u16 width = image->width;
    u8 *pixels = image->pixels;

    if (size == 0)
        pixels += height * ((width + 1) >> 1) * strip;
    else
        pixels += height * (width << (size - 1)) * strip;

    func_000E5170(size, pixels, ((const s32 *)D_8019E1B0)[image->format], width, height, 0, 0, 0, 0);
    func_000E5780((u8 *)image);
    return width;
}

void func_000E50BC(u32 resource, s32 group, s32 index, u16 strip, u16 strip_height)
{
    s32 height = strip_height;
    OverlayTexture *image = boot_command_stream_dispatch(resource, group, -3, index);
    u8 size = image->texel_size;
    u16 width = image->width;
    u8 *pixels = image->pixels;

    if (size == 0)
        pixels += ((width + 1) >> 1) * strip;
    else
        pixels += (width << (size - 1)) * strip;

    func_000E5170(size, pixels, ((const s32 *)D_8019E1B0)[image->format], width, height, 0, 0, 0, 0);
    func_000E5780((u8 *)image);
}

#define MAX_ONE(n) ((n) < 1 ? 1 : (n))
#define DXT(n) ((2048 + MAX_ONE(n) - 1) / MAX_ONE(n))
#define LAST_TEXEL(n) ((n) < 2047 ? (n) : 2047)
#define TILE_MASKS(tile) \
    ((tile) | COMBAT_DRAW_FIELD(wrap_t, 18, 2) | COMBAT_DRAW_FIELD(mask_t, 14, 4) | \
     COMBAT_DRAW_FIELD(wrap_s, 8, 2) | COMBAT_DRAW_FIELD(mask_s, 4, 4))
#define LOAD_TEXTURE(load_size, render_size, words, last, line_bytes) { \
    COMBAT_DRAW_PAIR(0xFD000000 | COMBAT_DRAW_FIELD(format, 21, 3) | ((load_size) << 19), (u32)pixels); \
    COMBAT_DRAW_PAIR(0xF5000000 | COMBAT_DRAW_FIELD(format, 21, 3) | ((load_size) << 19), \
                     TILE_MASKS(0x07000000)); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF3000000, 0x07000000 | COMBAT_DRAW_FIELD(LAST_TEXEL(last), 12, 12) | \
                     COMBAT_DRAW_FIELD(DXT(words), 0, 12)); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR(0xF5000000 | COMBAT_DRAW_FIELD(format, 21, 3) | ((render_size) << 19) | \
                     COMBAT_DRAW_FIELD(((line_bytes) + 7) >> 3, 9, 9), TILE_MASKS(0)); \
    COMBAT_DRAW_PAIR(0xF2000000, 0 | COMBAT_DRAW_FIELD((width - 1) * 4, 12, 12) | \
                     COMBAT_DRAW_FIELD((height - 1) * 4, 0, 12)); \
}

void func_000E5170(u8 size, u8 *pixels, s32 format, u32 width, u32 height,
                   u8 mask_s, u8 mask_t, s32 wrap_s, s32 wrap_t)
{
    if (width == 0)
        return;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    switch (size) {
    case 0:
        LOAD_TEXTURE(2, 0, width / 16, ((width * height + 3) >> 2) - 1, width >> 1);
        break;
    case 1:
        LOAD_TEXTURE(2, 1, width / 8, ((width * height + 1) >> 1) - 1, width);
        break;
    case 2:
        LOAD_TEXTURE(2, 2, width / 4, width * height - 1, width * 2);
        break;
    case 3:
        LOAD_TEXTURE(3, 3, width / 2, width * height - 1, width * 2);
        break;
    }
}

#undef MAX_ONE
#undef DXT
#undef LAST_TEXEL
#undef TILE_MASKS
#undef LOAD_TEXTURE

void func_000E5780(u8 *data)
{
    if (((OverlayTexture *)data)->format == 2) {
        if (D_8018F480 < 2) {
            D_8018F480 = 2;
            COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        }
        if (((OverlayTexture *)data)->palette_count != 0) {
            COMBAT_DRAW_PAIR(0xFD100000, (u32)(data + (func_000E5938((OverlayTexture *)data) + 8)));
            COMBAT_DRAW_PAIR(0xE8000000, 0);
            COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF0000000, (((OverlayTexture *)data)->palette_count << 14) | 0x07000000);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
    } else if ((D_8018F480 == 2) | (D_8018F480 == 0)) {
        D_8018F480 = 1;
        COMBAT_DRAW_PAIR(0xE3001001, 0);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

static unsigned int func_000E5938(OverlayTexture *image)
{
    return (((u32)image->width << image->texel_size) >> 1) * image->height;
}
