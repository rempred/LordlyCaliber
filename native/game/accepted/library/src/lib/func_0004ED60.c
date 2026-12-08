#include "game/resource_arena.h"
#include "game/launch_config.h"

u32 resource_read_header_size(u32 resource);
void *resource_dma_read(void *destination, u32 resource);
void *resource_free(void *pointer);
u32 func_8007A7E0(const u8 *source);
u32 boot_lzss_decompress(u8 *destination, const u8 *source);

s32 func_0004ed60(s32 selector, Func0004ED60Launch *launch)
{
    u32 *buffer;
    u32 flags;
    u32 resource;
    u32 *decoded;
    s32 word_count;
    u32 unused[2];

    flags = 0;
    buffer = resource_alloc_tree_scan(resource_read_header_size(0x019A8804));
    resource_dma_read(buffer, 0x019A8804);
    selector *= 4;
    selector += (u32)buffer;
    resource = *(u32 *)selector;
    resource_free(buffer);

    buffer = resource_alloc_tree_scan(resource_read_header_size(resource));
    resource_dma_read(buffer, resource);
    selector = (s32)func_8007A7E0((const u8 *)buffer);
    decoded = resource_alloc_tree_scan(selector);
    boot_lzss_decompress((u8 *)decoded, (const u8 *)buffer);
    resource_free(buffer);

    word_count = selector / 4;
    selector = decoded[word_count - 1];
    if ((selector & 0xFF000000) == 0xFF000000) {
        selector &= 0xFF;
    } else {
        selector = 0;
    }
    launch->terminal_class = selector;

    selector = 0;
    if (word_count > 0) {
        do {
            if (decoded[selector] == 0x80000008) {
                flags |= 4;
                launch->field_6 = 1;
            }
            if (decoded[selector] == 0x80000007) {
                flags |= 2;
                launch->field_4 = decoded[selector + 1];
            }
            if (decoded[selector] == 0x80000006) {
                flags |= 1;
                launch->environment = decoded[selector + 1];
            }
            if ((flags == 4) || (decoded[selector] == 0x80000001)) {
                break;
            }
            selector++;
        } while (selector < word_count);
    }
    return (s32)resource_free(decoded);
}
