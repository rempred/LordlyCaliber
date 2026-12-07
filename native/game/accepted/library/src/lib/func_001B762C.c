#include "game/scenario_1b_sprite.h"

u8 *func_001B7630(u8 *texture, u32 page)
{
    u32 width;
    s32 height;
    u32 pixel_bytes;
    u32 alpha_bytes;
    u32 offset;
    u32 page_index;
    u8 *record;
    u8 format;
    u8 flags;
    if (texture == ((void *)0)) {
        return ((void *)0);
    }
    format = texture[3];
    width = *(u16 *)(texture + 4);
    height = *(u16 *)(texture + 6);
    if (format & 2) {
        pixel_bytes = ((width + 3) >> 2 << 4) * height;
        alpha_bytes = 0;
    } else if (format & 4) {
        pixel_bytes = ((width + 7) >> 3 << 3) * height;
        if (format & 1) {
            alpha_bytes = ((width + 15) >> 4 << 3) * height;
        } else {
            alpha_bytes = pixel_bytes;
        }
    } else {
        pixel_bytes = ((width + 3) >> 2 << 3) * height;
        if (format & 1) {
            alpha_bytes = ((width + 15) >> 4 << 3) * height;
        } else {
            alpha_bytes = ((width + 7) >> 3 << 3) * height;
        }
    }
    offset = 8;
    record = texture + 8;
    for (page_index = 0; page_index < texture[2]; page_index++) {
        if (page_index == page) {
            return record;
        }
        flags = record[3];
        offset += 8;
        if (flags & 1) {
            offset += pixel_bytes;
        }
        if (flags & 2) {
            offset += alpha_bytes;
        }
        if (flags & 4) {
            offset += 0x200;
        }
        record = texture + offset;
    }
    return ((void *)0);
}
