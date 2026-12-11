#include "game/ovl04_window_records.h"

extern s32 D_800E79A0;
s32 func_80076F5C(u16 flags, void *callback, s16 x, s16 y, s16 x2, s16 y2, u16 layer);

s32 ui_set_scroll_window(s32 callback, s16 x, s16 y, s16 height, u16 flags)
{
    s32 slot = func_80076F5C(0xC800, (void *)callback, x, y, x, y, 0xF000);

    g_state_slot_records[slot].x2 = g_state_slot_records[slot].x + D_800E79A0 - 1;
    if (g_state_slot_records[slot].x2 >= 320) {
        g_state_slot_records[slot].x2 = 319;
        g_state_slot_records[slot].x = 320 - D_800E79A0;
    }
    if (g_state_slot_records[slot].x < 0) {
        g_state_slot_records[slot].x = 0;
    }
    g_state_slot_records[slot].y2 = g_state_slot_records[slot].y + D_800E79A0 - 1;
    if (g_state_slot_records[slot].y2 >= 240) {
        g_state_slot_records[slot].y2 = 239;
        g_state_slot_records[slot].y = 240 - D_800E79A0;
    }
    if (g_state_slot_records[slot].y < 0) {
        g_state_slot_records[slot].y = 0;
    }
    if (g_state_slot_records[slot].y >= 128) {
        g_state_slot_records[slot].flags2 |= 0x10;
        g_state_slot_records[slot].y -= 28;
        g_state_slot_records[slot].y2 -= 28;
    }
    g_state_slot_records[slot].unk28 = height;
    g_state_slot_records[slot].unk2A = flags;
    return slot;
}

static s32 func_0000FC44(const u8 *text)
{
    s32 count = 0;
    u8 code;

    while ((code = *text++) != 0) {
        text += code >> 7;
        count++;
    }
    return count;
}

