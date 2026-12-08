#include "game/army_org.h"
#include "game/army_records.h"

u16 func_000bacec(void) {
    s32 n = 0;
    s32 i;
    for (i = 0; i < 0x1E; i++) {
        s32 l = g_army_squad_order[i];
        u8 *b;
        ArmyOrgWorkspace *g;
        if (l == 0xFF) {
            continue;
        }
        b = g_army_org_workspace;
        g = (ArmyOrgWorkspace *)(b + l * sizeof(ArmyOrgSquad));
        if (g->squads[0].leader != 0xFF && !(g->squads[0].flags & 8)) {
            (b + n)[0x1A92] = l;
            n++;
        }
    }
    return n;
}
