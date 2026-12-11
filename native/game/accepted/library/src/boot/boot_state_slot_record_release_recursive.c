#include "game/ovl04_window_records.h"

void *resource_free(void *record);
void bzero(void *destination, int length);

void boot_state_slot_record_release_recursive(s32 slot);

static inline void release_children(s32 slot)
{
    s32 index;
    if (slot >= 0) {
        for (index = 0; index < 6; index++) {
            if (index != slot && (g_state_slot_records[index].flags & 0x8000) &&
                g_state_slot_records[index].parent == slot) {
                boot_state_slot_record_release_recursive(index);
            }
        }
    }
}

void boot_state_slot_record_release_recursive(s32 slot)
{
    s32 index;
    if (g_state_slot_records[slot].flags3 & 8) {
        release_children(slot);
    }
    if (g_state_slot_records[slot].exit) {
        g_state_slot_records[slot].exit(slot);
    }
    for (index = 0; index < 10; index++) {
        if (g_state_slot_records[slot].slotsA[index]) {
            resource_free(g_state_slot_records[slot].slotsA[index]);
        }
    }
    resource_free(g_state_slot_records[slot].data);
    bzero(&g_state_slot_records[slot], sizeof(Scene));
}
