#include "game/boot_archive_record.h"

extern ResourceArchiveTemplate D_801BA460;
extern u8 D_801BA604;
void *resource_dma_read(void *destination, u32 key);
u32 resource_read_header_size(u32 key);
void *resource_free(void *allocation);
void *resource_alloc(u32 bytes);
u32 func_0000ABE0(const u8 *source);
u32 boot_lzss_decompress(u8 *destination, const u8 *source);
s32 func_001EE3F4(u8 *data, u8 first, u8 second);
void *func_001EE548(void);
void *func_001E9E78(void *data);

void *func_001E3440(s32 index)
{
    u32 *table, *record;
    u32 key, bytes;
    u8 *source, *decoded;

    if (D_801BA604 == 0) {
        table = resource_dma_read(0, 0x16B3D18);
        record = resource_dma_read(0, table[index]);
        key = record[0];
        resource_free(table);
        resource_free(record);
    } else {
        u32 *keys = resource_dma_read(0, 4);
        key = keys[index];
        resource_free(keys);
    }
    bytes = resource_read_header_size(key);
    source = resource_dma_read(0, key);
    if (*(u16 *)source == 0x4855) {
        func_001EE3F4(source, 1, 0);
        decoded = func_001EE548();
    } else if (*(u16 *)source == 0x4235) {
        func_001EE3F4(source, 1, 0);
        decoded = func_001EE548();
    } else {
        if (source[2] == '-' && source[3] == 'l' && source[4] == 'h') {
            ResourceArchiveInput input = D_801BA460.input;
            ResourceArchiveRequest request = D_801BA460.request;
            input.buffer = source;
            input.size = bytes;
            boot_resource_archive_load_many(&input, &request, 1);
            decoded = request.buffer;
        } else {
            decoded = resource_alloc(func_0000ABE0(source));
            boot_lzss_decompress(decoded, source);
        }
        resource_free(source);
        decoded = func_001E9E78(decoded);
    }
    return decoded;
}
