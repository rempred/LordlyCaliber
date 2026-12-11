#include "game/army_org.h"
#include "game/army_records.h"

void bzero(void *memory, s32 bytes);

void army_org_compact_squad_order(void) {
    u8 seen[30];
    s32 i;
    s32 n;
    bzero(seen, 30);
    n = 0;
    for (i = 0; i < 30; i++) {
        s32 g = g_army_squad_order[i];
        if (g != 0xFF && ARMY_ORG_WORKSPACE->squads[g].leader != 0xFF) {
            if (++seen[g] == 1) {
                g_army_squad_order[n] = g;
                n++;
            }
        } else {
            g_army_squad_order[n] = 0xFF;
        }
    }
    for (i = 0; i < 30; i++) {
        if (ARMY_ORG_WORKSPACE->squads[i].leader != 0xFF && seen[i] == 0) {
            g_army_squad_order[n] = i;
            n++;
            seen[i]++;
        }
    }
    if (n < 30) {
        g_army_squad_order[n] = 0xFF;
    }
}
