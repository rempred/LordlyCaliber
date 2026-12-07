#include "common/types.h"

void func_0012AE10(u8 *slots, u8 *legion, u8 formation)
{
    switch (formation) {
    case 1: case 2: case 3: case 4:
    case 5: case 6: case 7: case 8:
        slots[0] = legion[2];
        slots[1] = legion[3];
        slots[2] = legion[4];
        slots[3] = legion[5];
        slots[4] = legion[6];
        break;
    case 0:
        slots[0] = legion[2];
        slots[2] = legion[4];
        if (slots[2] == 0xFF) {
            slots[2] = legion[3];
            slots[1] = 0xFF;
        } else {
            slots[1] = legion[3];
        }
        slots[3] = legion[5];
        if (slots[3] == 0xFF) {
            slots[3] = legion[6];
            slots[4] = 0xFF;
        } else {
            slots[4] = legion[6];
        }
        break;
    }
}
