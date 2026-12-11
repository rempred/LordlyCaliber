#include "common/types.h"

extern u8 D_8023DF18[];
extern u8 D_8023E5A0[];
extern u8 D_8023E5D0[];

s32 func_0028abfc(s32 id) {
    s16 slot;
    u8 start;

    for (slot = 0; D_8023DF18[slot] != 0xFF; slot++) {
        if (D_8023DF18[slot] == (u8)id) {
            u8 count = D_8023E5D0[slot];
            if (count == 0) {
                return 0;
            }
            count += (u8)-1;
            start = D_8023E5A0[slot];
            count += start;
            return count;
        }
    }
    return 0;
}
