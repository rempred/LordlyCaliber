#include "game/descriptor_15_image_state.h"
#include "game/boot_archive_record.h"
#include "common/bcopy.h"

extern ResourceArchiveTemplate D_801B9B30;
u32 resource_read_header_size(u32 key);
void *resource_alloc(u32 bytes);
void *resource_free(void *pointer);
void *resource_dma_read(void *destination, u32 key);
void *resource_load_decompressed(u32 key);

typedef struct { ResourceArchiveTemplate input, output; } ArchivePair;

void func_001D8850(void)
{
    ArchivePair first, second;
    u8 *base = D_801B848C->prefix;
    {
        u32 *directory = resource_alloc(resource_read_header_size(0x32BB3E));
        u32 key, size;
        u8 *source;

        resource_dma_read(directory, 0x32BB3E);
        key = directory[5];
        resource_free(directory);
        size = resource_read_header_size(key);
        source = resource_alloc(size);
        resource_dma_read(source, key);
        if (source[2] == '-' && source[3] == 'l' && source[4] == 'h') {
            first.input = D_801B9B30;
            first.output = D_801B9B30;
            first.input.input.buffer = source;
            first.input.input.size = size;
            boot_resource_archive_load_many(&first.input.input, &first.output.request, 1);
            memcpy(first.output.request.buffer, base, first.output.request.size);
            resource_free(first.output.request.buffer);
            resource_free(first.input.input.buffer);
        }
    }
    {
        u32 *directory = resource_alloc(resource_read_header_size(0x32BB3E));
        u32 key, size;
        u8 *source;

        resource_dma_read(directory, 0x32BB3E);
        key = directory[6];
        resource_free(directory);
        size = resource_read_header_size(key);
        source = resource_alloc(size);
        resource_dma_read(source, key);
        if (source[2] == '-' && source[3] == 'l' && source[4] == 'h') {
            second.input = D_801B9B30;
            second.output = D_801B9B30;
            second.input.input.buffer = source;
            second.input.input.size = size;
            boot_resource_archive_load_many(&second.input.input, &second.output.request, 1);
            memcpy(second.output.request.buffer, base + 0x1000, second.output.request.size);
            resource_free(second.output.request.buffer);
            resource_free(second.input.input.buffer);
        }
    }
    D_801B848C->images[0] = resource_load_decompressed(0x1A90644);
    D_801B848C->images[1] = resource_load_decompressed(0x1A933C4);
}
