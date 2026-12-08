#include "common/types.h"

void *resource_dma_read(void *buffer, u32 key);
void *resource_free(void *pointer);

void func_0021488C(u8 class_id, u8 *first, u8 *second, u8 *third)
{
    u8 *resource = resource_dma_read(0, 0x31D32C);
    u8 *table = resource + ((s32 *)resource)[1];
    int offset;

    for (offset = 0; table[offset] != 0xFF; offset += 4) {
        if (table[offset] == class_id) {
            break;
        }
    }
    if (first) {
        *first = table[offset + 1];
    }
    if (second) {
        *second = table[offset + 2];
    }
    if (third) {
        *third = table[offset + 3];
    }
    resource_free(resource);
}
