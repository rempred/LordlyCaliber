#include "game/ovl04_window_records.h"

extern u16 g_boot_state_slot_queue_service_gate;
extern u8 D_800C4C10[];

void boot_state_slot_queue_rebuild_priority_order(void)
{
    s32 slot, rank, ordered_slot, count;
    u16 *const order = (u16 *)D_800C4C10;
    u16 *const following = (u16 *)D_800C4C10 + 1;

    g_boot_state_slot_queue_service_gate = 0;
    for (slot = 0; slot < 6; slot++) {
        if (g_state_slot_records[slot].flags & 0x8000) {
            for (rank = g_boot_state_slot_queue_service_gate - 1; rank >= 0; rank--) {
                u16 previous = order[rank];
                u16 active = g_state_slot_records[slot].unk0E;
                u16 earlier = g_state_slot_records[previous].unk0E;
                if (active <= earlier) {
                    break;
                }
                following[rank] = previous;
            }
            following[rank] = slot;
            g_boot_state_slot_queue_service_gate++;
        }
    }

    count = g_boot_state_slot_queue_service_gate;
    rank = count + 10;
    for (slot = 0; slot < g_boot_state_slot_queue_service_gate; slot++) {
        ordered_slot = order[slot];
        if (g_state_slot_records[ordered_slot].unk0E) {
            g_state_slot_records[ordered_slot].unk0E = rank--;
        }
    }
}
