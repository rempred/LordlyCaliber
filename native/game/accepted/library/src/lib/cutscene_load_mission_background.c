/*
 * Load the three mission card background resources from keys 17 to 19.
 * Duplicate the middle image's pixel data and seed the two scroll offsets.
 */
#include "game/chapter_card.h"

extern void *resource_dma_read(void *buffer, u32 key);
extern void *resource_load_decompressed(u32 key);
extern void *resource_free(void *buffer);
extern void *resource_alloc(u32 size);
#include "game/boot_memory_copy.h"

void func_002878F4(void)
{
    u8 *buffer = resource_dma_read(0, 0x01890C90);
    TitleImageHeader *image;
    s32 rowBytes;
    s32 payloadBytes;

    D_8023E588 = resource_load_decompressed(((u32 *)buffer)[17]);
    D_8023E584 = resource_load_decompressed(((u32 *)buffer)[18]);
    D_8023E580 = resource_load_decompressed(((u32 *)buffer)[19]);
    resource_free(buffer);

    image = D_8023E584;
    rowBytes = cutscene_image_row_bytes(image->field03, image->width);
    payloadBytes = rowBytes * ((TitleImageHeader *)D_8023E584)->height;
    /* Reuse the pointer local after releasing the directory to retain KMC's allocation. */
    buffer = resource_alloc(payloadBytes * 2);
    memcpy_aligned(buffer, (u8 *)D_8023E584 + 8, payloadBytes);
    memcpy_aligned(buffer + payloadBytes, (u8 *)D_8023E584 + 8, payloadBytes);

    resource_free(D_8023E584);
    D_8023E584 = buffer;
    D_8023E58C = 0;
    D_8023E590 = 160;
}
