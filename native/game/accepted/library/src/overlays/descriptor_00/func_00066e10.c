#include "game/ovl00_image.h"
#include "game/ovl00_image_layout.h"

void *resource_alloc_mode1_wrapper(u32 size);
void memcpy_aligned(void *destination, void *source, s32 size);
void *resource_free(void *allocation);

static inline u32 part_size(u8 format, ImagePart *part)
{
    if (format == 1) return ((((u32)part->width + 3) >> 2) << 3) * part->height;
    if (format == 3) return ((((u32)part->width + 3) >> 2) << 4) * part->height;
    {
        u32 words = (part->width + 3U) >> 2;
        u32 half_words = (part->width + 7U) >> 3;
        return ((half_words + words) << 3) * part->height;
    }
}

void *func_00066e10(void *source)
{
    ImageHeader *header = source;
    u32 payload_size;

    if (header->magic == 0x4235) {
        ImagePart *part = (ImagePart *)(header + 1);
        u8 *copy;
        ImagePart **next;
        u32 index;
        u32 size;

        payload_size = part_size(header->format, part);
        size = payload_size + sizeof(ImageHeader) + sizeof(ImagePart);
        copy = resource_alloc_mode1_wrapper(size);
        memcpy_aligned(copy, header, size);
        next = &((ImagePart *)(copy + sizeof(ImageHeader)))->next;
        *next = 0;
        for (index = 1; index < header->count; index++) {
            part = (ImagePart *)((u8 *)part + (payload_size + sizeof(ImagePart)));
            payload_size = part_size(header->format, part);
            size = payload_size + sizeof(ImagePart);
            *next = resource_alloc_mode1_wrapper(size);
            memcpy_aligned(*next, part, size);

            next = &(*next)->next;
            *next = 0;
        }
        resource_free(header);
        return copy;
    } else {
        SingleImageHeader *image = source;
        u32 width = image->width;
        u32 stride;

        if (image->size_code == 3) stride = ((width + 3) >> 2) << 4;
        else if (image->size_code == 2) stride = ((width + 3) >> 2) << 3;
        else if (image->size_code == 1) stride = ((width + 7) >> 3) << 3;
        else stride = ((width + 15) >> 4) << 3;
        payload_size = stride * image->height + sizeof(SingleImageHeader);
        image = resource_alloc_mode1_wrapper(payload_size);
        memcpy_aligned(image, source, payload_size);
        resource_free(source);
        return image;
    }
}
