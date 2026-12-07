#include "game/ovl04_window_records.h"

extern u8 D_8019EE48;

int func_000fa314(u8 windowId)
{
    int slot;

    for (slot = 0; slot < 6; slot++) {
        if ((g_state_slot_records[slot].flags & 0x8000) &&
            g_state_slot_records[slot].owner == func_000E5968 &&
            g_state_slot_records[slot].unk8F == windowId) {
            return (g_state_slot_records[slot].unk8A & 1) * 2;
        }
    }
    return (D_8019EE48 & 2) ? 3 : 1;
}
