#include "game/army_org.h"

u8 func_000c1578(u16 l, u16 k) {
    if (l < 0x80) {
        if (k < 9) {
            u8 *b = g_army_org_workspace;
            u8 *g = b + l * (s32)sizeof(ArmyOrgSquad);
            g += k;
            return ((ArmyOrgWorkspace *)g)->squads[0].members[0];
        } else {
            u16 n = (*(u16 *)((u8 *)(g_army_org_workspace) + (0x19A)));
            if (n < 13) {
                return (g_army_org_workspace + n)[0x1A21];
            }
        }
    }
    return 0xFF;
}
