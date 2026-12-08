#include "game/army_org.h"
#include "game/army_records.h"

void func_000badd4(void) {
    s32 n = 0;
    s32 i;
    for (i = 0; i < 6; i++) {
        s32 sq = g_army_legion_order[i];
        u8 *b;
        ArmyOrgWorkspace *g;
        if (sq == 0xFF) {
            continue;
        }
        b = g_army_org_workspace;
        g = (ArmyOrgWorkspace *)(b + sq * sizeof(ArmyOrgLegion));
        if (g->legions[0].count != 0) {
            (b + n)[0x1AB0] = sq;
            n++;
        }
    }
}
