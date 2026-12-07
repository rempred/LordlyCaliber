#include "game/loader_2447a0_entries.h"
#include "game/loader_2447a0.h"

void func_00248708(Loader244Counter *counter, u16 radiusX, u16 radiusY,
                   u16 centerX, u16 centerY, u16 field10, u16 alpha, u16 end, u8 direction)
{
    counter->radiusX = radiusX;
    counter->radiusY = radiusY;
    counter->centerX = centerX;
    counter->centerY = centerY;
    if (!direction) {
        counter->current = 0;
        counter->end = end;
    } else {
        counter->current = end;
        counter->end = counter->current;
    }
    counter->field10 = field10;
    counter->alpha = alpha;
    counter->direction = direction;
}
