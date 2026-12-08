#include "game/ovl_17_records.h"
#include "game/boot_archive_record.h"
#include "game/resource_arena.h"

extern void *D_8019C8D0[4];
extern ResourceArchiveTemplate D_8019C86C;

void bzero(void *destination, unsigned int bytes);
void *resource_load_decompressed(u32 key);
u32 resource_read_header_size(u32 key);
void *resource_dma_read(void *buffer, u32 key);
void *resource_free(void *buffer);
void *resource_alloc(u32 size);
u32 func_8007A7E0(const u8 *source);
u32 boot_lzss_decompress(u8 *destination, const u8 *source);

extern inline void copy_archive_template(ResourceArchiveTemplate *destination)
{
    *destination = D_8019C86C;
}

void func_0006ce7c(void)
{
    void *buffer;
    u32 *additional_keys;
    u32 payload_key;
    u32 payload_size;
    u8 *packed;

    bzero(D_8019C8D0, sizeof(D_8019C8D0));
    D_8019C8D0[0] = resource_load_decompressed(0x01DB156C);
    buffer = resource_alloc_tree_scan(resource_read_header_size(0x018855FE));
    resource_dma_read(buffer, 0x018855FE);
    payload_key = ((u32 *)buffer)[8];
    payload_size = resource_read_header_size(payload_key);
    resource_free(buffer);

    packed = resource_alloc_tree_scan(payload_size);
    resource_dma_read(packed, payload_key);
    if (packed[2] == '-' && packed[3] == 'l' && packed[4] == 'h') {
        ResourceArchiveTemplate input, request;
        copy_archive_template(&input);
        copy_archive_template(&request);
        input.input.buffer = packed;
        input.input.size = payload_size;
        boot_resource_archive_load_many(&input.input, &request.request, 1);
        buffer = request.request.buffer;
    } else {
        buffer = resource_alloc(func_8007A7E0(packed));
        boot_lzss_decompress(buffer, packed);
    }
    resource_free(packed);
    D_8019C8D0[1] = buffer;
    additional_keys = resource_dma_read(0, 0x021C3B04);
    D_8019C8D0[2] = resource_dma_read(0, additional_keys[0]);
    D_8019C8D0[3] = resource_dma_read(0, additional_keys[1]);
    resource_free(additional_keys);
}
