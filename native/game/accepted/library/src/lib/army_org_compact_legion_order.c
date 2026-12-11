#include "game/army_org.h"
#include "game/army_records.h"

void bzero(void *memory, s32 bytes);

void army_org_compact_legion_order(void) {
    u8 seen[10];
    s32 i;
    s32 n;
    bzero(seen, 10);
    n = 0;
    for (i = 0; i < 10; i++) {
        s32 g = g_army_legion_order[i];
        if (g != 0xFF) {
            ArmyOrgLegion *gr = ARMY_ORG_WORKSPACE->legions;
            if (gr[g].count != 0) {
                if (++seen[g] == 1) {
                    g_army_legion_order[n] = g;
                    n++;
                }
                continue;
            }
        }
        g_army_legion_order[n] = 0xFF;
    }
    for (i = 0; i < 10; i++) {
        ArmyOrgLegion *gr = ARMY_ORG_WORKSPACE->legions;
        if (gr[i].count != 0 && seen[i] == 0) {
            g_army_legion_order[n] = i;
            n++;
            seen[i]++;
        }
    }
    if (n < 6) {
        g_army_legion_order[n] = 0xFF;
    }
}
