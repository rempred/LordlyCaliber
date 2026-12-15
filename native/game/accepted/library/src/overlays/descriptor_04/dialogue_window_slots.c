/*
 * Create dialogue slots and look them up by window ID.
 * Pack the window parameters for func_000E5968 and update the flags
 * of one matching window or all active dialogue windows.
 */
#include "game/ovl04_window_records.h"

extern u8 D_8019EE48;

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

s32 func_000fa120(u16 value88, s16 value8C, u16 value94) {
    s32 slot = ui_set_scroll_window((s32)func_000E5968, 0, 0, 0, 0);
    g_state_slot_records[slot].unk88 = (value88 >> 8) | 0x80;
    g_state_slot_records[slot].unk89 = value88;
    if (value8C >= 0) {
        g_state_slot_records[slot].unk8A = 0x40;
        g_state_slot_records[slot].unk8C = value8C >> 8;
        g_state_slot_records[slot].unk8D = value8C;
    } else {
        g_state_slot_records[slot].unk8A = 0xC0;
        g_state_slot_records[slot].unk8C = 0;
        g_state_slot_records[slot].unk8D = 0;
    }
    g_state_slot_records[slot].unk94 = value94 >> 8;
    g_state_slot_records[slot].unk8B = 0;
    g_state_slot_records[slot].unk95 = value94;
    g_state_slot_records[slot].unk8F = 0xFF;
    g_state_slot_records[slot].unk96 = 0;
    g_state_slot_records[slot].unk97 = 0;
    return slot;
}

s32 func_000fa280(s32 windowId, s32 value96, s32 value88, s32 value8B, u8 flag, s32 value8C, s32 value94) {
    s32 slot = func_000f9ff8(windowId, value96, value88, value8B, flag);
    g_state_slot_records[slot].unk8C = (u16)value8C >> 8;
    g_state_slot_records[slot].unk8D = value8C;
    g_state_slot_records[slot].unk94 = (u16)value94 >> 8;
    g_state_slot_records[slot].unk95 = value94;
    return slot;
}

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

s32 func_000fa3b0(void) {
    s32 slot;
    for (slot = 0; slot < 6; slot++) {
        if ((g_state_slot_records[slot].flags & 0x8000) &&
            g_state_slot_records[slot].owner == func_000E5968 &&
            g_state_slot_records[slot].unk8F == 0xFF) {
            if (g_state_slot_records[slot].unk8A & 1) {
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

void func_000fa460(u8 windowId)
{
    int slot;

    for (slot = 0; slot < 6; slot++) {
        if ((g_state_slot_records[slot].flags & 0x8000) &&
            g_state_slot_records[slot].owner == func_000E5968 &&
            g_state_slot_records[slot].unk8F == windowId) {
            g_state_slot_records[slot].unk8A |= 2;
            g_state_slot_records[slot].unk0E = 0xF000;
            return;
        }
    }
}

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
