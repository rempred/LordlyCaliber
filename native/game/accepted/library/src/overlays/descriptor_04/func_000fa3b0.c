#include "game/ovl04_window_records.h"

extern u8 D_8019EE48;
s32 func_000fa3b0(void) {
    s32 i;
    for (i = 0; i < 6; i++) {
        if ((g_state_slot_records[i].flags & 0x8000) && g_state_slot_records[i].owner == D_80198BE8 && g_state_slot_records[i].unk8F == 0xFF) {
            if (g_state_slot_records[i].unk8A & 1) {
                goto two;
            }
            return 0;
        }
    }
    if (!(D_8019EE48 & 2)) {
        goto one;
    }
    return 3;
two:
    return 2;
one:
    return 1;
}
