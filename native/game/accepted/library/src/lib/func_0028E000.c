#include "common/types.h"

static inline void set_direction_flags(u8 direction, u8 *horizontal, u8 *vertical) {
    switch (direction) {
    case 3:
        *vertical = 1;
        break;
    case 6:
        *vertical = 1;
        break;
    case 2:
    case 7:
        *horizontal = 1;
        break;
    case 1:
    case 8:
        *horizontal = 1;
        *vertical = 1;
        break;
    }
}

void func_0028E000(s16 direction, u8 *horizontal, u8 *vertical, s32 *x, s32 *y) {
    set_direction_flags(direction, horizontal, vertical);
    switch (direction) {
    case 1:
        *horizontal = 1;
        *vertical = 1;
        *x = 0;
        *y = 0;
        break;
    case 2:
        *horizontal = 1;
        *x = 8;
        *y = 0;
        break;
    case 3:
        *vertical = 1;
        *x = 0;
        *y = 8;
        break;
    case 4:
        *x = 8;
        *y = 8;
        break;
    case 5:
        *x = 8;
        *y = 0;
        break;
    case 6:
        *vertical = 1;
        *x = 0;
        *y = 0;
        break;
    case 7:
        *x = 8;
        *y = 8;
        *horizontal = 1;
        break;
    case 8:
        *x = 0;
        *y = 8;
        *horizontal = 1;
        *vertical = 1;
        break;
    }
    if (direction >= 5) {
        *y += 16;
    }
}
