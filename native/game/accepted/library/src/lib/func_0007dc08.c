#include "common/types.h"

extern u8 D_801A6954[][2];

s8 func_0007dc08(u8 first, u8 second)
{
    s32 index;
    /* Keeping the first endpoint on a local base reproduces the two table cursors. */
    u8 (*pairs)[2] = D_801A6954;

    for (index = 0; index < 40; index++) {
        if (first == pairs[index][0] && second == D_801A6954[index][1]) {
            return index + 1;
        }
        if (first == D_801A6954[index][1] && second == pairs[index][0]) {
            return -(index + 1);
        }
    }
    return 0;
}
