/*
 * Read decimal text arguments and identify two-byte character leads.
 * func_0005148c exposes the text renderer's width calculation to UI code.
 */
#include "common/types.h"

unsigned short func_0004f3c8(signed char *text);

s32 func_00051400(u8 **cursor)
{
    s16 digit;
    s32 zero_code;
    u8 *text = *cursor;
    s32 value = 0;
    u8 next_byte;

    if (*text != 0) {
        do {
            u8 *next = text + 1;
            *cursor = next;
            zero_code = '0';
            next_byte = text[1];
            digit = next_byte - zero_code;
            if ((u32)digit >= 10) {
                break;
            }
            value = ((value * 10) - zero_code) + next_byte;
            text = next;
        } while (next_byte != 0);
    }
    return value;
}

s32 func_00051450(u8 code) {
    if (code < 0x81 || (u8)(code + 0x60) < 0x40 || code >= 0xFD) {
        return 0;
    }
    return 1;
}

int func_0005148c(void *text)
{
    return func_0004f3c8(text);
}
