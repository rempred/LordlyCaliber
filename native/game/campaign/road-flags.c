/* Resident event-command writer. This owner cannot call world-overlay code:
 * events also run when that overlay is absent. Only these 40 bits are saved. */
#include "common/types.h"
extern u8 world_path_flags[5];

void campaign_event_road_set(u32 id, u32 open) {
    u32 bit = (id & 255) - 1;
    if (bit < 40) {
        u8 *byte = &world_path_flags[bit >> 3];
        u32 mask = 1u << (bit & 7);
        *byte ^= (*byte ^ (0u - (open & 1))) & mask;
    }
}
