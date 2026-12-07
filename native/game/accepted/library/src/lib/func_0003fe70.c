#include "game/sound_request_queue.h"

void func_0003fe70(void)
{
    int slot;
    for (slot = 15; slot >= 0; slot--)
        D_800EB8F0[slot].command = 0;
    for (slot = 15; slot >= 0; slot--)
        D_800EB970[slot].state = 0;
    D_800EBAF0 = 0;
}
