#include "game/scenario_item_views.h"

extern u8 *D_80196AF8;
extern u8 D_80191010[];
extern u16 D_80190EBC[];

/* The reserve count precedes the three-Soldier value by one byte. */
#define RESERVE_COUNT (((u8 *)D_80190EBC)[0xC5])
#define FULL_VALUE (D_80190EBC[0x63])

u16 func_000bbbf0(u8 *state)
{
    /* The caller passes the menu state. Retail fetches it again for each list test. */
    u16 assigned = 0;
    int index;
    for (index = 0; index < D_80196AF8[0x1DEC]; index++) {
        u8 member = (D_80196AF8 + index * 2)[0x1BEF];
        u8 shortfall = 3 - func_00040FF4(0, member);
        u8 needed = shortfall;
        if (needed != 3 && !(D_80191010[member] & 4)) {
            int reserve_count = RESERVE_COUNT;
            u8 available = reserve_count;
            if (available >= needed) {
                D_80190EBC[member] = FULL_VALUE;
                assigned += needed;
                RESERVE_COUNT -= shortfall;
            } else if (available != 0) {
                D_80190EBC[member] += (FULL_VALUE / 3U) * available;
                assigned += available;
                RESERVE_COUNT = 0;
            } else {
                break;
            }
            if (!RESERVE_COUNT) {
                break;
            }
        }
    }
    return assigned;
}
