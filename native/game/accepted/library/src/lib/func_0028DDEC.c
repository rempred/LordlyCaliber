#include "common/types.h"

void func_0028DDEC(u8 direction, u8 *horizontal, u8 *vertical) {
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
