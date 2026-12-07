#include "game/boot_command_stream.h"
#include "game/ovl02_texture.h"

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

    func_000E5170(size, pixels, D_8019E1B0[image->format], width, height, 0, 0, 0, 0);
    func_000E5780((u8 *)image);
    return width;
}
