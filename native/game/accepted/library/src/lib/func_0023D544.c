#include "common/types.h"

typedef struct {
    u8 header[4];
    u16 width, height;
} Image;
typedef struct {
    Image *image;
    u8 reserved[0x10];
    s16 x, y;
} Layer;
typedef struct {
    u8 reserved[0x18];
    Image *image;
    u8 reserved_1C[0x4C];
} Entity;
typedef struct {
    Entity entities[4];
    u8 reserved[0xC];
    Layer layers[6];
} BootContext;
extern BootContext *D_801EFE48;
u32 func_00201E38(s32, u32);

#define RED(p) (((p) >> 8) & 0xF8)
#define GREEN(p) (((p) >> 3) & 0xF8)
#define BLUE(p) (((p) << 2) & 0xF8)

static inline void blend_pixel(u32 input, u16 *previous, u32 alpha)
{
    u32 color, brightness, r, g, b;
    color = input;
    r = RED(color);
    g = GREEN(color);
    b = BLUE(color);
    brightness = (30 * r + 59 * g + 11 * b) / 300;
    r = brightness * 220 / 100;
    g = brightness * 180 / 100;
    b = brightness * 120 / 100;
    color = *previous;
    r = (RED(color) * (255 - alpha) + r * alpha) / 255;
    g = (GREEN(color) * (255 - alpha) + g * alpha) / 255;
    b = (BLUE(color) * (255 - alpha) + b * alpha) / 255;
    *previous = ((r & 0xF8) << 8) + ((g & 0xF8) << 3) + ((b & 0xF8) >> 2);
}

void func_0023D544(s32 layer_index, s32 entity_index)
{
    Layer *layer = &D_801EFE48->layers[layer_index];
    Entity *entity = &D_801EFE48->entities[entity_index];
    Image *source = layer->image;
    s32 x = layer->x;
    Image *destination = entity->image;
    s32 y = layer->y;
    s32 source_stride = func_00201E38(2, source->width);
    s32 destination_stride = func_00201E38(2, destination->width);
    Image *mask = (Image *)((u8 *)source + source_stride * source->height);
    s32 mask_stride = func_00201E38(1, (mask + 1)->width);
    u8 *source_row = (u8 *)(layer->image + 1);
    u8 *mask_row = (u8 *)(mask + 2);
    u16 *pixels = (u16 *)(entity->image + 1);
    s32 row, col;
    for (row = 0; row < source->height; row++) {
        if (y + row >= 0 && y + row < destination->height) {
            for (col = 0; col < source->width; col++) {
                s32 alpha;
                u16 *out;
                if (col + x < 0 || col + x >= destination->width) continue;
                alpha = mask_row[col];
                if (!alpha) continue;
                out = (u16 *)((u32)(((y + row) * destination_stride / 2 + x + col) * sizeof(u16)) + (u32)pixels);
                blend_pixel(((u16 *)source_row)[col], out, alpha);
            }
            source_row += source_stride;
            mask_row += mask_stride;
        }
    }
}
