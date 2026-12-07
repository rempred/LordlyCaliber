#include "game/ovl04_window_records.h"

int ui_set_scroll_window(int callback, s16 x, s16 y, s16 height, u16 flags);

int func_000f9ff8(u8 windowId, u16 value96, u16 value88, u8 value8B, u8 flag)
{
    int slot = ui_set_scroll_window((int)func_000E5968, 0, 0, 0, 0);

    g_state_slot_records[slot].unk88 = value88 >> 8;
    g_state_slot_records[slot].unk89 = value88;
    g_state_slot_records[slot].unk8A = 0;
    if (flag) {
        g_state_slot_records[slot].unk8A = 4;
    }
    g_state_slot_records[slot].unk8B = value8B;
    g_state_slot_records[slot].unk8F = windowId;
    g_state_slot_records[slot].unk96 = value96 >> 8;
    g_state_slot_records[slot].unk97 = value96;
    g_state_slot_records[slot].unk8C = 0;
    g_state_slot_records[slot].unk8D = 0;
    g_state_slot_records[slot].unk94 = 0;
    g_state_slot_records[slot].unk95 = 0;
    return slot;
}
