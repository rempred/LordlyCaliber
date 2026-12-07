#include "game/scenario_loader_165fc0.h"
#include "common/types.h"

extern u8 *D_8021EF00;
u8 func_0016DB68(u16 *buttons)
{
    u8 direction = 0;
    if (*buttons & 0x800)
        direction = 1;
    else if (*buttons & 0x400)
        direction = 2;
    if (*buttons & 0x100)
        direction |= 4;
    else if (*buttons & 0x200)
        direction |= 8;

    if (direction == 0) {
        D_8021EF00[0x67] = 15;
    } else if (direction == 1 || direction == 2 || direction == 4 || direction == 8) {
        D_8021EF00[0x67] |= 1 << D_8021EF00[0x66];
        D_8021EF00[0x66]++;
        D_8021EF00[0x66] &= 3;
    } else {
        D_8021EF00[0x67] = 0;
        D_8021EF00[0x68] = direction;
    }
    if (D_8021EF00[0x67] != 15)
        direction = D_8021EF00[0x68];
    switch (direction) {
    case 4: return 0;
    case 5: return 1;
    case 1: return 2;
    case 9: return 3;
    case 8: return 4;
    case 10: return 5;
    case 2: return 6;
    case 6: return 7;
    default: return 0xFF;
    }
}
