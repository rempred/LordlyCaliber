#include "game/ovl_17_records.h"
#include "game/boot_archive_record.h"
#include "game/resource_arena.h"

extern void *D_8019C8D0[4];
extern ResourceArchiveTemplate D_8019C86C;

void bzero(void *destination, unsigned int bytes);
void *func_0002e138(u32 key);
u32 func_0002def4(u32 key);
void *func_0002dfb8(void *buffer, u32 key);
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
    D_8019C8D0[0] = func_0002e138(0x01DB156C);
    buffer = resource_alloc_tree_scan(func_0002def4(0x018855FE));
    func_0002dfb8(buffer, 0x018855FE);
    payload_key = ((u32 *)buffer)[8];
    payload_size = func_0002def4(payload_key);
    resource_free(buffer);

    packed = resource_alloc_tree_scan(payload_size);
    func_0002dfb8(packed, payload_key);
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
    additional_keys = func_0002dfb8(0, 0x021C3B04);
    D_8019C8D0[2] = func_0002dfb8(0, additional_keys[0]);
    D_8019C8D0[3] = func_0002dfb8(0, additional_keys[1]);
    resource_free(additional_keys);
}
