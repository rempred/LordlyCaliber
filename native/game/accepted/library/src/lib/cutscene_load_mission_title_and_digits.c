/*
 * Advance the mission number and load its label, digits and title assets.
 * Use directory 0x01890C90 and omit the tens image for a single digit.
 */
#include "game/chapter_card.h"

extern void *resource_dma_read(void *buffer, u32 key);
extern void *resource_load_decompressed(u32 key);
extern void *resource_free(void *buffer);
extern u8 D_801936A7;
extern u8 D_801936AB;

void func_002893E4(void)
{
    u32 *keys;
    u8 sequence;
    u8 tens;
    TitleImageHeader *thirdImage;

    void *buffer = 0;
    u8 *counter = &D_801936AB;

    ++*counter;
    keys = resource_dma_read(buffer, 0x01890C90);
    D_8023E594 = resource_load_decompressed(keys[32 + D_801936A7]);
    D_8023E598 = resource_load_decompressed(keys[30]);
    thirdImage = resource_load_decompressed(keys[31]);
    sequence = *counter;
    D_8023E59C = thirdImage;
    tens = (u32)sequence / 10;
    if (tens != 0) {
        D_8023DE10 = resource_load_decompressed(keys[20 + tens]);
    } else {
        D_8023DE10 = 0;
    }
    D_8023DE14 = resource_load_decompressed(keys[20 + (u8)((u32)sequence % 10)]);
    resource_free((u8 *)keys);
}
