#include "game/scenario_1b_sprite.h"

typedef struct {
    u8 magic0, magic1, field_02, flags;
    u16 width, height;
} ImageHeader;

void *resource_alloc(u32);
void *resource_free(void *);

static inline u8 *primary_data(ImageHeader *header)
{
    ImageHeader *record = (ImageHeader *)func_001B7630((u8 *)header, 0);
    if (record == 0)
        return 0;
    if (record->flags & 1)
        return (u8 *)(record + 1);
    return 0;
}

static inline u32 expand_pixel(u32 pixel)
{
    u32 result = ((u32)(pixel & 0xF800) << 16) | ((u32)(pixel & 0x07C0) << 13);
    result |= (pixel & 0x003E) << 10;
    if (pixel & 1)
        result |= 0xFF;
    return result;
}

static inline u32 expand_alpha(u32 pixel, u32 alpha)
{
    u32 result =
        ((u32)(pixel & 0xF800) << 16) | ((u32)(pixel & 0x07C0) << 13) | ((u32)(pixel & 0x003E) << 10);
    result |= alpha;
    return result;
}

u8 *func_001B81D8(u8 *input, u32 page, u16 *table, u8 *attribute)
{
    ImageHeader *source = (ImageHeader *)func_001B78F8(input, page);
    s32 color_pitch;
    u32 width, height;
    s32 output_pitch, alpha_pitch;
    ImageHeader *result;
    s32 output_bytes;
    u32 *destination;
    u32 x, y;

    if (source == 0)
        return 0;
    if (attribute != 0)
        *attribute = ((u8 *)source)[12];
    width = source->width;
    height = source->height;
    output_pitch = ((width + 3) >> 2) * 16;
    output_bytes = output_pitch * (s32)height;
    if (source->flags & 2) {
        color_pitch = output_pitch;
        alpha_pitch = 0;
    } else if (source->flags & 4) {
        color_pitch = ((width + 7) >> 3) * 8;
        if (source->flags & 1)
            alpha_pitch = ((width + 15) >> 4) * 8;
        else
            alpha_pitch = color_pitch;
    } else {
        color_pitch = ((width + 3) >> 2) * 8;
        if (source->flags & 1)
            alpha_pitch = ((width + 15) >> 4) * 8;
        else
            alpha_pitch = ((width + 7) >> 3) * 8;
    }
    result = resource_alloc(output_bytes + 8);
    result->magic0 = 0x36;
    result->magic1 = 0x34;
    result->field_02 = 0;
    result->flags = 3;
    result->width = width;
    result->height = height;
    destination = (u32 *)(result + 1);
    if (!(source->flags & 2)) {
        if (source->flags & 4) {
            u8 *primary;
            u8 *alpha;
            primary = primary_data(source);
            alpha = func_001B7754((u8 *)source, 0);
            if (source->flags & 1) {
                for (y = 0; y < height; y++) {
                    for (x = 0; x < width; x += 2) {
                        u32 pixel = expand_pixel(table[primary[x]]);
                        u32 high_alpha;
                        u32 low_alpha;
                        u32 second_pixel;
                        pixel &= 0xFFFFFF00;
                        high_alpha = alpha[x >> 1] & 0xF0;
                        pixel |= high_alpha;
                        pixel |= high_alpha >> 4;
                        destination[x] = pixel;
                        second_pixel = expand_pixel(table[primary[x + 1]]);
                        second_pixel &= 0xFFFFFF00;
                        low_alpha = alpha[x >> 1] & 0x0F;
                        destination[x + 1] = second_pixel | (low_alpha << 4) | low_alpha;
                    }
                    destination = (u32 *)((u8 *)destination + output_pitch);
                    primary += color_pitch;
                    alpha += alpha_pitch;
                }
            } else {
                for (y = 0; y < height; y++) {
                    for (x = 0; x < width; x++) {
                        u32 pixel = expand_pixel(table[primary[x]]);
                        destination[x] = (pixel & 0xFFFFFF00) | alpha[x];
                    }
                    destination = (u32 *)((u8 *)destination + output_pitch);
                    primary += color_pitch;
                    alpha += alpha_pitch;
                }
            }
        } else {
            u16 *primary;
            u8 *alpha;
            primary = (u16 *)primary_data(source);
            alpha = func_001B7754((u8 *)source, 0);
            if (source->flags & 1) {
                for (y = 0; y < height; y++) {
                    for (x = 0; x < width; x += 2) {
                        u32 pixel = expand_pixel(primary[x]);
                        u32 high_alpha;
                        u32 low_alpha;
                        u32 second_pixel;
                        pixel &= 0xFFFFFF00;
                        high_alpha = alpha[x >> 1] & 0xF0;
                        pixel |= high_alpha;
                        pixel |= high_alpha >> 4;
                        destination[x] = pixel;
                        second_pixel = expand_pixel(primary[x + 1]);
                        second_pixel &= 0xFFFFFF00;
                        low_alpha = alpha[x >> 1] & 0x0F;
                        destination[x + 1] = second_pixel | (low_alpha << 4) | low_alpha;
                    }
                    destination = (u32 *)((u8 *)destination + output_pitch);
                    primary = (u16 *)((u8 *)primary + color_pitch);
                    alpha += alpha_pitch;
                }
            } else {
                for (y = 0; y < height; y++) {
                    u16 *color_pixel = (u16 *)primary;
                    u8 *alpha_pixel = alpha;
                    for (x = 0; x < width; x += 2) {
                        destination[x] = expand_alpha(*color_pixel++, *alpha_pixel++);
                        destination[x + 1] = expand_alpha(*color_pixel++, *alpha_pixel++);
                    }
                    destination = (u32 *)((u8 *)destination + output_pitch);
                    primary = (u16 *)((u8 *)primary + color_pitch);
                    alpha += alpha_pitch;
                }
            }
        }
    }
    resource_free(source);
    return (u8 *)result;
}
