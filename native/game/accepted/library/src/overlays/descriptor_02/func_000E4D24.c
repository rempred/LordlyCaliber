#include "game/boot_command_stream.h"
#include "game/ovl02_texture.h"

void func_000E4D24(u32 resource, s32 group, s32 index)
{
    OverlayTexture *image = boot_command_stream_dispatch(resource, group, -3, index);
    u16 width = image->width;
    u16 span;
    u8 mask_s;

    TEXTURE_DIMENSION_MASK(mask_s, span, width);

    func_000E5170(image->texel_size, image->pixels, D_8019E1B0[image->format],
                  width, image->height, mask_s, 0, 0, 2);
    func_000E5780((u8 *)image);
}
