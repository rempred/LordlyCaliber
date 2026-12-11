#include "game/descriptor_15_tasks.h"
#include "game/boot_archive_record.h"

extern ResourceArchiveTemplate D_801BA434;
u32 resource_read_header_size(u32 key);
void *resource_dma_read(void *destination, u32 key);

static inline void load_slot(s32 index)
{
    Descriptor15TaskScene *scene = D_801B94B8;
    ResourceArchiveInput input = D_801BA434.input;
    ResourceArchiveRequest request = D_801BA434.request;
    u32 size;
    u8 *source;

    request.record_index = index;
    size = resource_read_header_size(0x3745DE);
    source = resource_alloc(size);
    resource_dma_read(source, 0x3745DE);
    input.size = size;
    input.buffer = source;
    boot_resource_archive_load_many(&input, &request, 1);
    resource_free(source);
    scene->slots[index].data = request.buffer;
}

void func_001E0B60(void)
{
    load_slot(0);
    load_slot(1);
    load_slot(2);
    load_slot(3);
}

static void func_001E0E58(u8 *pixels, s16 *width, s16 *offset)
{
    s16 left, right;
    s16 x, y;

    if (pixels != 0) {
        left = 0;
        right = 0;
        for (x = 0; x < 16; x++) {
            for (y = 0; y < 14; y++) {
                u8 value;
                if ((x & 1) == 0) value = pixels[(y << 3) + (x >> 1)] & 0xF0;
                else value = pixels[(y << 3) + (x >> 1)] & 0xF;
                if (value != 0) {
                    left = x;
                    y = 14;
                    x = 16;
                }
            }
        }
        for (x = 0; x < 16; x++) {
            for (y = 0; y < 14; y++) {
                u8 value;
                if ((x & 1) == 0) value = pixels[(y << 3) + (7 - (x >> 1))] & 0xF0;
                else value = pixels[(y << 3) + (7 - (x >> 1))] & 0xF;
                if (value != 0) {
                    right = x;
                    y = 14;
                    x = 16;
                }
            }
        }
        *width = 16 - (left + right);
        *offset = -left;
    }
}
