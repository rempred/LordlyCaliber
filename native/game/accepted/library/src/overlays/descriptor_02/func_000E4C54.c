#include "game/boot_command_stream.h"
#include "game/ovl02_texture.h"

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
    do {
        u32 limit = height;
        mask_t = 0;
        span = 1;
        while (span < limit) {
            mask_t++;
            span <<= 1;
        }
    } while (0);
    func_000E5170(image->texel_size, image->pixels, D_8019E1B0[image->format],
                  width, height, mask_s, mask_t, 0, 0);
    func_000E5780((u8 *)image);
}
