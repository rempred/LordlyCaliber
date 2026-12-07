#include "common/types.h"
#include "common/bcopy.h"

typedef struct TextBanks { s32 key[21]; } TextBanks;
extern const TextBanks D_80190E4C;
extern void *resource_alloc(u32 bytes);
extern void *resource_free(void *pointer);
extern u8 *func_000559f8(u8 *destination, s32 key, s32 entry);
extern s32 func_00055b28(u8 *source, u8 *destination, const u8 *supplied_text);

void func_000564d0(u8 *destination, s32 bank, s32 entry, s32 option)
{
    TextBanks banks = D_80190E4C;
    u8 *original = resource_alloc(0x500);
    u8 *scratch = resource_alloc(0x500);
    u8 *cursor;
    s32 replacements;
    s32 column;
    u8 *output;
    u8 *expanded;

    expanded = scratch;
    func_000559f8(original, banks.key[bank], entry);
    cursor = original;
    do {
        replacements = func_00055b28(cursor, expanded, (u8 *)option);
        memcpy(expanded, cursor, 0x500);
    } while (replacements);
    resource_free(scratch);
    output = destination;
    column = 0;
    for (;;) {
        u8 byte = cursor[0];
        u8 next = cursor[1];
        s32 lead = byte & 0xff;
        u32 first = (u16)lead;
        s32 pair;
        if ((first == '\r') & (next == '\n')) {
            break;
        }
        if (first <= 0x80 || (((u32)(lead - 0xa0) < 0x40) | (first >= 0xfd))) {
            if ((first == '@') & (next == 'n')) {
                column = -1;
            }
            *output++ = *cursor++;
        } else {
            if ((first == 0x81) & (next == 0x97)) {
                column = -1;
            }
            *output++ = *cursor++;
            *output++ = *cursor++;
        }
        lead = cursor[0];
        column++;
        next = cursor[1];
        if (column >= 128) {
            pair = next | (lead << 8);
            if ((pair != 0x0d0a) & (pair != 0x8197)) {
                *output++ = 0x81;
                *output++ = 0x97;
                column = 0;
            }
        }
    }
    *output = 0;
    resource_free(original);
}
