#include "common/types.h"

#define DISTANCE(value, center) (((value) - (center) > 0) ? (value) - (center) : (center) - (value))

void func_000b47fc(s16 x0, s16 y0, s16 x1, s16 y1,
                   s16 *left, s16 *top, s16 *right, s16 *bottom)
{
    if (DISTANCE(x0, 160) >= DISTANCE(x1, 160)) {
        *left = x0;
        *right = x0 + 8;
    } else {
        *left = x1 - 8;
        *right = x1;
    }
    if (DISTANCE(y0, 120) > DISTANCE(y1, 120)) {
        *top = y0;
        *bottom = y0 + 8;
    } else {
        *top = y1 - 8;
        *bottom = y1;
    }
}
