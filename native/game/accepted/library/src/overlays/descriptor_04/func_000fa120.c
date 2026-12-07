#include "game/ovl04_window_records.h"

s32 ui_set_scroll_window(s32 a, s16 x, s16 y, s16 b, u16 c);
s32 func_000fa120(u16 a, s16 b, u16 c) {
    s32 i = ui_set_scroll_window((s32)D_80198BE8, 0, 0, 0, 0);
    g_state_slot_records[i].unk88 = (a >> 8) | 0x80;
    g_state_slot_records[i].unk89 = a;
    if (b >= 0) {
        g_state_slot_records[i].unk8A = 0x40;
        g_state_slot_records[i].unk8C = b >> 8;
        g_state_slot_records[i].unk8D = b;
    } else {
        g_state_slot_records[i].unk8A = 0xC0;
        g_state_slot_records[i].unk8C = 0;
        g_state_slot_records[i].unk8D = 0;
    }
    g_state_slot_records[i].unk94 = c >> 8;
    g_state_slot_records[i].unk8B = 0;
    g_state_slot_records[i].unk95 = c;
    g_state_slot_records[i].unk8F = 0xFF;
    g_state_slot_records[i].unk96 = 0;
    g_state_slot_records[i].unk97 = 0;
    return i;
}
