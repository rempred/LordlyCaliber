#include "game/boot_command_stream.h"
#include "game/ovl02_texture.h"

u8 *func_000E4BE0(u32 resource, s32 group, s32 index)
{
    OverlayTexture *image = boot_command_stream_dispatch(resource, group, -3, index);

    func_000E5170(image->texel_size, image->pixels, D_8019E1B0[image->format],
                  image->width, image->height, 0, 0, 0, 0);
    func_000E5780((u8 *)image);
    return (u8 *)image;
}
