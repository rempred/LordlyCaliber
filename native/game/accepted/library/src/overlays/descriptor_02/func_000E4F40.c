#include "game/boot_command_stream.h"
#include "game/ovl02_texture.h"

void func_000E4F40(u32 resource, s32 group, s32 index)
{
    OverlayTexture *image = boot_command_stream_dispatch(resource, group, -3, index);
    u16 height = image->height;
    u16 span;
    u8 mask_t;

    TEXTURE_DIMENSION_MASK(mask_t, span, height);

    func_000E5170(image->texel_size, image->pixels, D_8019E1B0[image->format],
                  image->width, height, 0, mask_t, 0, 1);
    func_000E5780((u8 *)image);
}
