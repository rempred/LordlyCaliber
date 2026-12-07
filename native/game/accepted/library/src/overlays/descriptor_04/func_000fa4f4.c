#include "game/ovl04_window_records.h"

void func_000fa4f4(u8 windowId)
{
    int slot;

    for (slot = 0; slot < 6; slot++) {
        if ((g_state_slot_records[slot].flags & 0x8000) &&
            g_state_slot_records[slot].owner == func_000E5968 &&
            g_state_slot_records[slot].unk8F == windowId) {
            g_state_slot_records[slot].flags |= 0x1000;
            return;
        }
    }
}
