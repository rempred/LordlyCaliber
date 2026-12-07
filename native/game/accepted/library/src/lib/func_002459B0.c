#include "game/loader_2447a0_entries.h"
#include "game/loader_2447a0_state.h"
#include "game/loader_2447a0_cache.h"
#include "game/image_pixel_write.h"

extern s32 func_00201E08(s32 size, s32 width, s32 height);
extern u32 func_00202A2C(u8 *image, u8 *palette, u32 format, u32 size, u32 width, u32 height, u32 x, u32 y);

typedef struct {
    u16 field00;
    u8 format, size;
    u16 width, height;
    u8 pixels[1];
} Loader244Image;

static inline Loader244Image *cached_image(s32 index)
{
    D_801D7D60.timers[index] = 15;
    return (Loader244Image *)D_801D7D60.images[index];
}

static inline Loader244Image *load_image(s32 index, s32 key)
{
    D_801D7D60.keys[index] = key;
    D_801D7D60.timers[index] = 15;
    D_801D7D60.images[index] = func_0020F6C4(0x377870, key);
    return (Loader244Image *)D_801D7D60.images[index];
}

static inline float sample_x(Loader244Path *path, float time)
{
    return sample(time, path->distance, path->x, path->cx, path->count);
}

static inline float sample_y(Loader244Path *path, float time)
{
    return sample(time, path->distance, path->y, path->cy, path->count);
}

static inline u32 read_pixel(Loader244Image *image, int x, int y)
{
    return func_00202A2C(image->pixels, 0, image->format, image->size, image->width, image->height, x, y);
}

static inline void update_links(void)
{
    u32 index;
    func_00248754(D_801D7EE0.counter);
    for (index = 0; index < 20; index++) {
        Loader244Link *link = &D_801D7EE0.links[index];
        if (link->type == 1) {
            Loader244Path *path = (Loader244Path *)link->values;
            Loader244Slot *slot = link->target;
            slot->x = sample_x(path, link->field0C + 0.875f);
            slot->y = sample_y(path, link->field0C + 0.875f);
            if (++link->field0C > path->duration) {
                memset_00023780(link, sizeof(*link));
            }
        } else if (link->type == 2) {
            Loader244Slot *slot = link->target;
            Loader244Path *path = (Loader244Path *)link->values;
            int start = link->field0C, count = link->count, step;
            for (step = 0; step < count; step++) {
                Loader244Slot *first = lookup_slot(0);
                int x = sample_x(path, (float)start / count + (float)step / count);
                int y = sample_y(path, (float)start / count + (float)step / count);
                Loader244Image *destination, *source;
                u32 color, rgb, sampledColor;
                u16 *palette;
                int row, col;
                int key, cacheIndex;

                key = first->field14;
                for (cacheIndex = 0; cacheIndex < 32; cacheIndex++) {
                    if (D_801D7D60.keys[cacheIndex] == key) goto found_destination;
                }
                for (cacheIndex = 0; cacheIndex < 32; cacheIndex++) {
                    if (D_801D7D60.keys[cacheIndex] == 0) goto allocate_destination;
                }
                destination = 0;
destination_ready:
                key = slot->field14;
                for (cacheIndex = 0; cacheIndex < 32; cacheIndex++) {
                    if (D_801D7D60.keys[cacheIndex] == key) goto found_source;
                }
                for (cacheIndex = 0; cacheIndex < 32; cacheIndex++) {
                    if (D_801D7D60.keys[cacheIndex] == 0) goto allocate_source;
                }
                source = 0;
source_ready:
                sampledColor = read_pixel(source, 0, 0);
                palette = (u16 *)((u8 *)destination + (func_00201E08(1, destination->width, destination->height) + 8));
                color = sampledColor;
                rgb = ((color >> 16) & 0xF800) | ((color >> 13) & 0x07C0) | ((color >> 10) & 0x003E);
                goto palette_ready;
allocate_source:
                source = load_image(cacheIndex, key);
                goto source_ready;
found_source:
                source = cached_image(cacheIndex);
                goto source_ready;
allocate_destination:
                destination = load_image(cacheIndex, key);
                goto destination_ready;
found_destination:
                destination = cached_image(cacheIndex);
                goto destination_ready;
palette_ready:
                /* Set the alpha byte for the opaque RGBA5551 palette entry. */
                color |= 0xFF;
                palette[1] = rgb | ((color & 255) != 0);
                for (row = 0; row < source->height; row++) {
                    for (col = 0; col < source->width; col++) {
                        u32 texel = read_pixel(source, col, row);
                        if (texel & 255) {
                            func_002023A4(destination->pixels, palette, 2, 1, destination->width, destination->height,
                                          x + col, y + row, texel);
                        }
                    }
                }
                link->field0C++;
                slot->count++;
            }
            if (link->field0C > path->duration * link->count) {
                memset_00023780(link, sizeof(*link));
            }
        }
    }
    func_0024576C();
    if (D_801D7EE0.fade[FADE_REMAINING]) {
        s16 ticks = --D_801D7EE0.fade[FADE_REMAINING];
        int alpha = ticks * 255 / D_801D7EE0.fade[FADE_DURATION];
        D_801D7EE0.alpha = alpha;
        if (D_801D7EE0.fade[FADE_REVERSE]) D_801D7EE0.alpha = 255 - alpha;
    } else {
        D_801D7EE0.alpha = D_801D7EE0.fade[FADE_REVERSE] ? 255 : 0;
    }
}

void func_002459B0(void)
{
    update_links();
}
