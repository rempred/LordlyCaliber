#include "game/stage_map_dialog_calls.h"
#include "game/ovl04_window_records.h"

extern void memset_00023780(void *buffer, int size);
extern s32 ui_set_scroll_window(s32 callback, s16 x, s16 y, s16 height, u16 flags);

static inline void set_text(s32 slot, u16 text, u8 flag4, u8 flag8)
{
    u32 flags;
    s16 high = (text / 256) | 0x80;

    g_state_slot_records[slot].unk89 = text;
    g_state_slot_records[slot].unk88 = high;
    flags = flag4 ? 4 : 0;
    if (flag8) flags |= 8;
    g_state_slot_records[slot].unk8A = flags;
}

static inline void set_geometry(s32 slot, u8 windowId, u16 x, u16 y, u16 targetX, u16 targetY,
                                s16 packed, u8 lowByte)
{
    g_state_slot_records[slot].unk8C = x >> 8;
    g_state_slot_records[slot].unk8D = x;
    g_state_slot_records[slot].unk8F = windowId;
    g_state_slot_records[slot].unk90[1] = 8;
    g_state_slot_records[slot].unk90[2] = (u32)packed >> 8;
    g_state_slot_records[slot].unk90[3] = lowByte;
    g_state_slot_records[slot].unk94 = y >> 8;
    g_state_slot_records[slot].unk95 = y;
    g_state_slot_records[slot].unk8E = targetX >> 8;
    g_state_slot_records[slot].unk90[0] = targetX;
    g_state_slot_records[slot].unk8B = targetY;
}

s32 func_000ec838(u8 windowId, u16 text, u16 x, u16 y,
                  u16 targetX, u16 targetY, s16 packed, u8 flag4, u8 flag8)
{
    u16 lowWord = packed;
    s32 slot = ui_set_scroll_window((s32)func_000E5968, 0, 0, 0, 0);

    memset_00023780(&g_state_slot_records[slot].unk88, 16);
    set_text(slot, text, flag4, flag8);
    set_geometry(slot, windowId, x, y, targetX, targetY, packed, lowWord);
    return slot;
}
