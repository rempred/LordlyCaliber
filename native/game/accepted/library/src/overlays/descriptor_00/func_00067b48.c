#include "game/battle_clash.h"
#include "game/ovl00_image.h"
#include "game/boot_archive_record.h"

u32 resource_read_header_size(u32 resource);
void *resource_dma_read(void *destination, u32 resource);
void *resource_alloc(u32 size);
void *resource_free(void *allocation);
u32 func_8007A7E0(const u8 *source);
u32 boot_lzss_decompress(u8 *destination, const u8 *source);
extern ResourceArchiveTemplate D_8019A63C;
extern u16 D_80197B60;
extern u8 D_801976D9, D_801976DA;
extern s8 D_80196AED;
extern void *D_80197774;

void func_00067b48(void)
{
    u32 *table;
    u32 resource;
    u32 size;
    u8 *raw;
    u8 *image;

    if (g_battle_clash_descriptor.flags & 8) {
        D_801976DA = 0x18;
        D_801976D9 = 1;
        D_80196AED = 0x31;
    }
    if (D_80197B60 != 0) {
        D_801976D9 = 1;
    }
    table = resource_alloc(resource_read_header_size(4));
    resource_dma_read(table, 4);
    resource = table[(u8)D_80196AED];
    resource_free(table);
    size = resource_read_header_size(resource);
    if (size != 0) {
        raw = resource_alloc(size);
        resource_dma_read(raw, resource);
        image = raw;
        if (raw[0] == 'H' && raw[1] == 'U') {
            func_00069328(raw, 1, 0);
            D_80197774 = func_0006947c();
        } else if (*(u16 *)image == 0x4235 && ((image[2] & 4) ? 1 : !(image[2] & 2))) {
            D_80197774 = func_00067844(image);
        } else if (raw[0] == 'B' && raw[1] == '5') {
            func_00069328(raw, 1, 0);
            D_80197774 = func_0006947c();
        } else if (raw[2] == '-' && raw[3] == 'l' && raw[4] == 'h') {
            ResourceArchiveInput input = D_8019A63C.input;
            ResourceArchiveRequest request = D_8019A63C.request;
            input.buffer = raw;
            input.size = size;
            boot_resource_archive_load_many(&input, &request, 1);
            D_80197774 = request.buffer;
            resource_free(raw);
            D_80197774 = func_00067844(D_80197774);
        } else {
            D_80197774 = resource_alloc(func_8007A7E0(raw));
            boot_lzss_decompress(D_80197774, raw);
            resource_free(raw);
            D_80197774 = func_00067844(D_80197774);
        }
    }
}
