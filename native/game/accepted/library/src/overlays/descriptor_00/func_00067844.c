#include "game/ovl00_image.h"
#include "game/ovl00_image_layout.h"
#include "game/boot_archive_record.h"

void *resource_alloc_mode1_wrapper(u32 size);
void memcpy_aligned(void *destination, void *source, s32 size);
void *resource_free(void *allocation);

extern ResourceArchiveTemplate D_8019A63C;

void *func_00067844(void *source)
{
    ImageHeader *header = source;
    u32 payload_size = 0;

    if (header->magic == 0x4235) {
        ImagePart *part = (ImagePart *)(header + 1);
        u8 *copy;
        ImagePart **next;
        u32 index;
        u32 size;

        if (header->format & 4) {
            ResourceArchiveInput input = D_8019A63C.input;
            ResourceArchiveRequest request = D_8019A63C.request;
            input.buffer = (u8 *)(part + 1);
            input.size = part->size;
            boot_resource_archive_load_many(&input, &request, 1);
            copy = resource_alloc_mode1_wrapper(request.size);
            memcpy_aligned(copy, request.buffer, request.size);
            resource_free(request.buffer);
        } else {
            payload_size = func_00067570(header->format, (u8 *)part);
            size = payload_size + sizeof(ImageHeader) + sizeof(ImagePart);
            copy = resource_alloc_mode1_wrapper(size);
            memcpy_aligned(copy, source, size);
        }
        next = &((ImagePart *)(copy + sizeof(ImageHeader)))->next;
        *next = 0;
        for (index = 1; index < header->count; index++) {
            if (header->format & 4) {
                ResourceArchiveInput input = D_8019A63C.input;
                ResourceArchiveRequest request = D_8019A63C.request;
                part = (ImagePart *)((u8 *)part + (part->size + sizeof(ImagePart)));
                input.buffer = (u8 *)(part + 1);
                input.size = part->size;
                boot_resource_archive_load_many(&input, &request, 1);
                *next = resource_alloc_mode1_wrapper(request.size);
                memcpy_aligned(*next, request.buffer, request.size);
                resource_free(request.buffer);
            } else {
                part = (ImagePart *)((u8 *)part + (payload_size + sizeof(ImagePart)));
                payload_size = func_00067570(header->format, (u8 *)part);
                size = payload_size + sizeof(ImagePart);
                *next = resource_alloc_mode1_wrapper(size);
                memcpy_aligned(*next, part, size);
            }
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
