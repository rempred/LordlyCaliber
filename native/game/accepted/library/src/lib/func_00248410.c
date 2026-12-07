#include "game/loader_2447a0_entries.h"
#include "game/loader_2447a0_vertex.h"

extern u8 D_801D7540[];

void func_00248410(Loader244Counter *counter)
{
    if (counter) {
        s32 current, end;
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801D7540);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        current = counter->current;
        end = counter->end;
        if (current < end) {
            func_00248134(counter->radiusX * (end - current) / end,
                          counter->radiusY * (end - current) / end,
                          counter->centerX, counter->centerY, counter->alpha);
        } else {
            Loader244Vertex *first = D_80197178;
            set_vertex(D_80197178++, counter->centerX - counter->radiusX, counter->centerY - counter->radiusY, counter->alpha);
            set_vertex(D_80197178++, counter->centerX - counter->radiusX, counter->centerY + counter->radiusY, counter->alpha);
            set_vertex(D_80197178++, counter->centerX + counter->radiusX, counter->centerY + counter->radiusY, counter->alpha);
            set_vertex(D_80197178++, counter->centerX + counter->radiusX, counter->centerY - counter->radiusY, counter->alpha);
            COMBAT_DRAW_PAIR(0x01004008, (u32)first);
            COMBAT_DRAW_PAIR(0x06000602, 0x00060402);
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}
