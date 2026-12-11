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
        *horizontal = 1;
        break;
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

s32 func_0028DE44(u8 first, u8 second, u8 *first_horizontal, u8 *first_vertical,
                 u8 *second_horizontal, u8 *second_vertical) {
    u8 mask = 15;

    set_direction_flags(second, second_horizontal, second_vertical);
    set_direction_flags(first, first_horizontal, first_vertical);
    switch (first) {
    case 1: mask &= 0xF5; break;
    case 2: mask &= 0xF9; break;
    case 3: mask &= 0xF6; break;
    case 4: mask &= 0xFA; break;
    case 5: mask &= 0x08; break;
    case 6: mask &= 0x02; break;
    case 7: mask &= 0x01; break;
    case 8: mask &= 0x04; break;
    }
    switch (second) {
    case 1: mask &= 0xF5; break;
    case 2: mask &= 0xF9; break;
    case 3: mask &= 0xF6; break;
    case 4: mask &= 0xFA; break;
    case 5: mask &= 0x02; break;
    case 6: mask &= 0x04; break;
    case 7: mask &= 0x08; break;
    case 8: mask &= 0x01; break;
    }
    switch (mask) {
    case 1: return 0;
    case 2: return 1;
    case 4: return 2;
    case 8: return 3;
    default: return 0;
    }
}
