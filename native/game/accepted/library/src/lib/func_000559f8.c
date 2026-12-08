#include "common/types.h"

extern void *resource_load_decompressed(u32 key);
extern void *resource_free(void *pointer);

u8 *func_000559f8(u8 *destination, s32 text_table_offset, s32 entry)
{
    u8 *table = resource_load_decompressed(text_table_offset);
    s32 remaining;
    u8 *output = destination;
    u8 *cursor = table;

    remaining = entry;
    while (remaining != 0) {
        s32 lead = cursor[0];
        u8 next = cursor[1];
        u32 first = (u16)lead;
        if (first <= 0x80 || (((u32)(lead - 0xa0) < 0x40) | (first >= 0xfd))) {
            if ((first == '\r') & (next == '\n')) {
                remaining--;
                cursor += 2;
            } else {
                cursor++;
            }
        } else {
            cursor += 2;
        }
    }
    for (;;) {
        u8 byte = cursor[0];
        u8 next = cursor[1];
        s32 lead = byte & 0xff;
        u32 first = (u16)lead;
        if (first <= 0x80 || (((u32)(lead - 0xa0) < 0x40) | (first >= 0xfd))) {
            if ((first == '\r') & (next == '\n')) {
                break;
            }
            cursor++;
            *output++ = byte;
        } else {
            cursor++;
            *output++ = byte;
            *output++ = *cursor++;
        }
    }
    output[0] = '\r';
    output[1] = '\n';
    resource_free(table);
    return output;
}
