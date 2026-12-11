#include "game/ovl04_window_records.h"

extern u8 D_800C4C10[];
extern u16 g_boot_state_slot_queue_service_gate;

void boot_state_slot_queue_record_step(void)
{
    s32 x_fixed = 0, y_fixed = 0;
    s32 index;
    const s32 right = 319, bottom = 239;

    for (index = 0; index < g_boot_state_slot_queue_service_gate; ++index) {
        s32 slot = ((u16 *)D_800C4C10)[index];
        u16 flags = g_state_slot_records[slot].flags;
        u8 finished_axes;

        if ((flags & 0xE800) != 0xE800 || (g_state_slot_records[slot].flags3 & 2)) {
            continue;
        }
        finished_axes = 0;
        if (!(flags & 0x400)) {
            g_state_slot_records[slot].unk2C = 0;
            g_state_slot_records[slot].flags |= 0x400;
        }

        {
            s32 stride = ((s32)g_state_slot_records[slot].unk28 * 256) / g_state_slot_records[slot].unk04[0];
            s32 mode = (g_state_slot_records[slot].flags2 & 0xC0);
            if ((mode == 0) || (mode == 0x40)) {
                x_fixed = ((g_state_slot_records[slot].x2 * 256) | (u8)g_state_slot_records[slot].unk2C) + stride;
                g_state_slot_records[slot].x2 = x_fixed >> 8;
                if (g_state_slot_records[slot].x2 >= g_state_slot_records[slot].x + g_state_slot_records[slot].unk28 - 1) {
                    g_state_slot_records[slot].x2 = g_state_slot_records[slot].x + g_state_slot_records[slot].unk28 - 1;
                    finished_axes |= 1;
                }
                if (g_state_slot_records[slot].x2 >= 320) {
                    g_state_slot_records[slot].x += right - g_state_slot_records[slot].x2;
                    g_state_slot_records[slot].x2 = right;
                    if (g_state_slot_records[slot].x < 0) {
                        g_state_slot_records[slot].x = 0;
                        finished_axes |= 1;
                    }
                }
            } else if ((mode == 0x40) || (mode == 0x80)) {
                x_fixed = ((g_state_slot_records[slot].x * 256) | (u8)g_state_slot_records[slot].unk2C) - stride;
                g_state_slot_records[slot].x = x_fixed >> 8;
                if (g_state_slot_records[slot].x <= g_state_slot_records[slot].x2 - g_state_slot_records[slot].unk28 + 1) {
                    g_state_slot_records[slot].x = g_state_slot_records[slot].x2 - g_state_slot_records[slot].unk28 + 1;
                    finished_axes |= 1;
                }
                if (g_state_slot_records[slot].x < 0) {
                    g_state_slot_records[slot].x2 -= g_state_slot_records[slot].x;
                    g_state_slot_records[slot].x = 0;
                    if (g_state_slot_records[slot].x2 >= 320) {
                        g_state_slot_records[slot].x2 = right;
                        finished_axes |= 1;
                    }
                }
            }
        }

        {
            s32 stride = ((s32)g_state_slot_records[slot].unk2A * 256) / g_state_slot_records[slot].unk04[0];
            s32 mode = (g_state_slot_records[slot].flags2 & 0x30);
            if ((mode == 0) || (mode == 0x20)) {
                y_fixed = ((g_state_slot_records[slot].y2 * 256) | (g_state_slot_records[slot].unk2C >> 8)) + stride;
                g_state_slot_records[slot].y2 = y_fixed >> 8;
                if (g_state_slot_records[slot].y2 >= g_state_slot_records[slot].y + g_state_slot_records[slot].unk2A - 1) {
                    g_state_slot_records[slot].y2 = g_state_slot_records[slot].y + g_state_slot_records[slot].unk2A - 1;
                    finished_axes |= 2;
                }
                if (g_state_slot_records[slot].y2 >= 240) {
                    g_state_slot_records[slot].y += bottom - g_state_slot_records[slot].y2;
                    g_state_slot_records[slot].y2 = bottom;
                    if (g_state_slot_records[slot].y < 0) {
                        g_state_slot_records[slot].y = 0;
                        finished_axes |= 2;
                    }
                }
            } else if ((mode == 0x10) || (mode == 0x20)) {
                y_fixed = ((g_state_slot_records[slot].y * 256) | (g_state_slot_records[slot].unk2C >> 8)) - stride;
                g_state_slot_records[slot].y = y_fixed >> 8;
                if (g_state_slot_records[slot].y <= g_state_slot_records[slot].y2 - g_state_slot_records[slot].unk2A + 1) {
                    g_state_slot_records[slot].y = g_state_slot_records[slot].y2 - g_state_slot_records[slot].unk2A + 1;
                    finished_axes |= 2;
                }
                if (g_state_slot_records[slot].y < 0) {
                    g_state_slot_records[slot].y2 -= g_state_slot_records[slot].y;
                    g_state_slot_records[slot].y = 0;
                    if (g_state_slot_records[slot].y2 >= 240) {
                        g_state_slot_records[slot].y2 = bottom;
                        finished_axes |= 2;
                    }
                }
            }
        }
        g_state_slot_records[slot].unk2C = ((u8)x_fixed << 8) | (u8)y_fixed;
        if (finished_axes == 3) {
            g_state_slot_records[slot].flags &= 0xF3FF;
        }
    }
}
