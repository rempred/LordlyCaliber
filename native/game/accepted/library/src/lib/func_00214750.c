#include "common/types.h"

void *resource_dma_read(void *buffer, u32 key);
void *resource_free(void *pointer);

static inline int lookup_value(int class_id)
{
    u8 *resource = resource_dma_read(0, 0x31D32C);
    u8 *table = resource + *(s32 *)resource;
    int offset;

    for (offset = 0; table[offset] != 0xFF; offset += 2) {
        if (table[offset] == class_id) {
            break;
        }
    }
    offset = table[offset + 1];
    resource_free(resource);
    return offset;
}

int func_00214750(int first_class, int second_class)
{
    int first = lookup_value(first_class);
    int second = lookup_value(second_class);

    if (!first_class) {
        return 0;
    }
    if (first == 99) {
        return 60;
    }
    if (first == second) {
        return 80;
    }
    if (first - second > 0) {
        if (first - second == 1) {
            goto adjacent;
        }
        return 30;
    }
    if (first != second - 1) {
        return 30;
    }
adjacent:
    return 60;
}
