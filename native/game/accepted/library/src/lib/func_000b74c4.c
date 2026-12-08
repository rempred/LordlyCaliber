#include "game/army_org.h"

extern u16 g_player_soldier_hp_table[];
extern u8 D_80191010[];
u16 func_000b86f8(u8 i);

void func_000b74c4(void) {
    ArmyOrgSquad *slots = &ARMY_ORG_WORKSPACE->squads[30];
    s32 i;
    u8 u;
    u8 *p;
    for (i = 0; i < 9; i++) {
        u = slots->members[i];
        if (u == 0xFF) {
            continue;
        }
        p = g_army_org_workspace + (u * sizeof(ArmyOrgMember) + ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, members));
        if (u < 100) {
            if (*p & 2) {
                *p &= ~2;
            }
        } else {
            if (*p & 2) {
                *p &= ~0x42;
            }
            ((u8 *)g_player_soldier_hp_table)[0xC5] += func_000b86f8(u);
            g_player_soldier_hp_table[u] = 0;
            D_80191010[u] = 0;
        }
    }
}
