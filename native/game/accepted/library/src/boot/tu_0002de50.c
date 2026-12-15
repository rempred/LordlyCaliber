#include "common/types.h"
#include "game/resource_arena.h"

#define DMA_ALIGNED(buffer) ((u8 *)((((u32)(buffer) + 15) >> 4) << 4))

extern u32 D_800ABD74;
extern u32 D_800ABD70;
static u32 D_800C47E0;
extern u8 resource_archive_rom_base[];

extern void func_0001a380(u32 rom_address, u8 *destination, u32 bytes);
extern void *resource_alloc(u32 bytes);
extern void *resource_alloc_mode1_wrapper(u32 bytes);
extern void *resource_dma_read(void *, u32);
extern u32 func_0000ABE0(const u8 *src);
extern u32 boot_lzss_decompress(u8 *dst, const u8 *src);
extern void *resource_free(void *);

void func_0002de50(u32 rom_address, u8 *destination, u32 bytes)
{
    u8 dma_scratch[32];
    u8 *source;
    u8 *cursor;

    source = DMA_ALIGNED(dma_scratch);
    if (bytes < 16) {
        /* Keep the copy cursor local to this branch so the direct path retains its incoming destination. */
        cursor = destination;
        func_0001a380(rom_address, source, (bytes + 1) & ~1U);
        bytes--;
        if (bytes != ~0U) {
            do {
                *cursor++ = *source++;
                bytes--;
            } while (bytes != ~0U);
        }
    } else {
        func_0001a380(rom_address, destination, (bytes + 1) & ~1U);
    }
}

/* Required independently callable empty entry at physical owner offset 0x9C. */
void func_0002DEEC(void)
{
}

static inline u32 resource_header_word(u32 key)
{
    u8 dma_scratch[32];
    u8 *source;
    u8 *destination;
    s32 remaining;
    u32 value;
    u32 key_mask;

    if (key == 0) return 0;
    if (key == D_800ABD74) return D_800ABD70;

    key_mask = 0x0FFFFFFF;
    source = DMA_ALIGNED(dma_scratch);
    destination = (u8 *)&D_800C47E0;
    func_0001a380((u32)(resource_archive_rom_base + (key & key_mask)), source, 4);
    remaining = 3;
    do {
        *destination++ = *source++;
        remaining--;
    } while (remaining != -1);

    value = D_800C47E0;
    D_800ABD74 = key;
    D_800ABD70 = value;
    return value;
}

u32 resource_read_header_size(u32 key)
{
    return resource_header_word(key);
}

void *resource_dma_read(void *buffer, u32 key)
{
    /* Preserve the 40-byte local DMA region at sp+0x10..sp+0x38. */
    u8 dma_scratch[40];
    u8 *source;
    /* The cursor and cached length occupy successive phases of the same word.
     * Keeping that local lifetime reproduces the original allocation. */
    union { u8 *cursor; u32 length; } work;
    u32 transfer_length;
    u32 key_mask;
    u32 value;
    u32 rom_address;
    s32 payload_remaining;
    s32 remaining;

    if (key == 0) {
        work.length = 0;
    } else if (key == D_800ABD74) {
        work.length = D_800ABD70;
    } else {
        key_mask = 0x0FFFFFFF;
        source = DMA_ALIGNED(dma_scratch);
        work.cursor = (u8 *)&D_800C47E0;
        func_0001a380((u32)(resource_archive_rom_base + (key & key_mask)), source, 4);
        remaining = 3;
        do {
            *work.cursor++ = *source++;
            remaining--;
        } while (remaining != -1);
        value = D_800C47E0;
        D_800ABD74 = key;
        work.length = value;
        D_800ABD70 = work.length;
    }

    if (buffer == 0) buffer = resource_alloc(work.length);
    source = DMA_ALIGNED(dma_scratch);
    transfer_length = (work.length + 1) & ~1U;
    rom_address = (u32)(resource_archive_rom_base + 4 + key);
    work.cursor = buffer;
    if (transfer_length < 16) {
        func_0001a380(rom_address, source,
                     (transfer_length + 1) & ~1U);
        payload_remaining = transfer_length - 1;
        if (transfer_length != 0) {
            do {
                *work.cursor++ = *source++;
                payload_remaining--;
            } while (payload_remaining != -1);
        }
    } else {
        func_0001a380(rom_address, buffer,
                     (transfer_length + 1) & ~1U);
    }
    return buffer;
}

/* Independently callable four-word body at owner offset 0x170. */
u32 func_0002E128(u32 key)
{
    return (u32)(resource_archive_rom_base + 4 + key);
}

void *resource_load_decompressed(u32 key)
{
    void *compressed;
    void *decoded;
    compressed = resource_alloc_tree_scan(resource_header_word(key));
    resource_dma_read(compressed, key);
    decoded = resource_alloc(func_0000ABE0(compressed));
    boot_lzss_decompress(decoded, compressed);
    resource_free(compressed);
    return decoded;
}

void *func_0002e240(u32 key)
{
    void *compressed;
    void *decoded;
    compressed = resource_alloc_tree_scan(resource_header_word(key));
    resource_dma_read(compressed, key);
    decoded = resource_alloc_mode1_wrapper(func_0000ABE0(compressed));
    boot_lzss_decompress(decoded, compressed);
    resource_free(compressed);
    return decoded;
}

void *func_0002e348(u32 key)
{
    void *compressed;
    void *decoded;
    compressed = resource_alloc_tree_scan(resource_header_word(key));
    resource_dma_read(compressed, key);
    decoded = resource_alloc_tree_scan(func_0000ABE0(compressed));
    boot_lzss_decompress(decoded, compressed);
    resource_free(compressed);
    return decoded;
}
