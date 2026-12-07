#include "game/ovl04_window_records.h"

void func_000fa56c(void)
{
    int slot;

    for (slot = 0; slot < 6; slot++) {
        if ((g_state_slot_records[slot].flags & 0x8000) &&
            g_state_slot_records[slot].owner == func_000E5968) {
            g_state_slot_records[slot].flags |= 0x1000;
        }
    }
}
