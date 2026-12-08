#include "game/army_org.h"
#include "game/member_sprite_count.h"

extern u8 D_80191010[];
extern u16 g_player_soldier_hp_table[];

/* The reserve count precedes the three-Soldier value by one byte. */
#define RESERVE_COUNT (((u8 *)g_player_soldier_hp_table)[0xC5])
#define FULL_VALUE (g_player_soldier_hp_table[0x63])

u16 army_org_replenish_soldiers_from_reserve(u8 *state)
{
    /* The caller passes the menu state. Retail fetches it again for each list test. */
    u16 assigned = 0;
    int index;

    for (index = 0; index < ARMY_ORG_WORKSPACE->list_count_1DEC; index++) {
        u8 member = (ARMY_ORG_WORKSPACE->list_entries + index)->value;
        u8 shortfall = 3 - func_00040FF4(0, member);
        u8 needed = shortfall;
        if (needed != 3 && !(D_80191010[member] & 4)) {
            int reserve_count = RESERVE_COUNT;
            u8 available = reserve_count;
            if (available >= needed) {
                g_player_soldier_hp_table[member] = FULL_VALUE;
                assigned += needed;
                RESERVE_COUNT -= shortfall;
            } else if (available != 0) {
                g_player_soldier_hp_table[member] += (FULL_VALUE / 3U) * available;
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
