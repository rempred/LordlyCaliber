#include "common/types.h"

s32 parse_decimal_inline(const u8 **cursor)
{
    u32 total = 0;
    u32 digit;

    while ((digit = **cursor) != 0) {
        (*cursor)++;
        if (digit - '0' >= 10u) {
            break;
        }
        total = (digit - '0') + total * 10u;
    }
    return (s32)total;
}
