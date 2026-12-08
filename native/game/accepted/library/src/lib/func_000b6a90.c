#include "game/army_org.h"

void D_801D8A60(s32 a);
void func_000b6a90(s32 dir) {
    if (g_army_org_workspace[0x1DFF] >= 2) {
        if (dir == -1) {
            D_801D8A60(2);
            do {
                g_army_org_workspace[0x9D] = (g_army_org_workspace[0x9D] == 0) ? 2 : g_army_org_workspace[0x9D] - 1;
            } while ((g_army_org_workspace + g_army_org_workspace[0x9D])[0x1E00] == 0);
        } else if (dir == 1) {
            D_801D8A60(2);
            do {
                g_army_org_workspace[0x9D] = (g_army_org_workspace[0x9D] + 1) % 3;
            } while ((g_army_org_workspace + g_army_org_workspace[0x9D])[0x1E00] == 0);
        }
    }
}
