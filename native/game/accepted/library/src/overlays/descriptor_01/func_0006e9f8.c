#include "game/ovl01_sprite.h"

u8 *func_0006e9f8(u8 *descriptor, u32 page)
{
    u32 width, height, pitch;
    u8 *entry = func_0006e8d4(descriptor, page);

    if (!entry) return 0;
    width = *(u16 *)(descriptor + 4);
    height = *(u16 *)(descriptor + 6);
    if (entry[3] & 2) {
        if (entry[3] & 1) {
            if (descriptor[3] & 2) pitch = ((width + 3) >> 2) << 4;
            else if (descriptor[3] & 4) pitch = ((width + 7) >> 3) << 3;
            else pitch = ((width + 3) >> 2) << 3;
            return entry + (8 + pitch * height);
        }
        return entry + 8;
    }
    return 0;
}
