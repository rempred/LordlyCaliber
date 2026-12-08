#include "game/ovl00_image.h"
#include "game/boot_archive_record.h"

u32 resource_read_header_size(u32 resource);
void *resource_dma_read(void *destination, u32 resource);
void *resource_alloc(u32 size);
void *resource_free(void *allocation);
u32 func_8007A7E0(const u8 *source);
u32 boot_lzss_decompress(u8 *destination, const u8 *source);
extern ResourceArchiveTemplate D_8019A63C;

void *func_00067da4(u32 resource)
{
    u32 size = resource_read_header_size(resource);
    u8 *raw;
    u8 *image;
    void *result;

    if (size != 0) {
        raw = resource_alloc(size);
        resource_dma_read(raw, resource);
        if (*(u16 *)raw == 0x4855) goto decode;
        if (*(u16 *)raw == 0x4235) {
            u8 flags = raw[2];
            image = raw;
            if (flags & 4) goto copy_raw;
            if (!(flags & 2)) goto copy_raw;
        decode:
            func_00069328(raw, 1, 0);
            result = func_0006947c();
        } else {
            if (raw[2] == '-' && raw[3] == 'l' && raw[4] == 'h') {
                ResourceArchiveInput input = D_8019A63C.input;
                ResourceArchiveRequest request = D_8019A63C.request;
                input.buffer = raw;
                input.size = size;
                boot_resource_archive_load_many(&input, &request, 1);
                result = request.buffer;
            } else {
                result = resource_alloc(func_8007A7E0(raw));
                boot_lzss_decompress(result, raw);
            }
            resource_free(raw);
            image = result;
        copy_raw:
            result = func_00067844(image);
        }
    } else {
        result = 0;
    }
    return result;
}
