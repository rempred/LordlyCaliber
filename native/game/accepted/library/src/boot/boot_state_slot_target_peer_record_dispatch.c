#include "common/types.h"

typedef struct {
    u16 flags;
    u8 unknown02[0xA0];
    s16 parent;
    u8 unknownA4[4];
} PeerSlot;

extern PeerSlot g_state_slot_records[];
void func_00008388(unsigned int slot);

void func_00007600(int target)
{
    int slot;

    if (target < 0) {
        return;
    }
    for (slot = 0; slot < 6; slot++) {
        if (slot != target && (g_state_slot_records[slot].flags & 0x8000)
            && g_state_slot_records[slot].parent == target) {
            func_00008388(slot);
        }
    }
}
