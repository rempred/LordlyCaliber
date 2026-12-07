#include "game/ovl04_window_records.h"

s32 func_000fa280(s32 id, s32 a, s32 b, s32 c, u8 flag, s32 d, s32 e) {
    s32 i = D_8019EE58(id, a, b, c, flag);
    g_state_slot_records[i].unk8C = (u16)d >> 8;
    g_state_slot_records[i].unk8D = d;
    g_state_slot_records[i].unk94 = (u16)e >> 8;
    g_state_slot_records[i].unk95 = e;
    return i;
}
