#include "game/army_org.h"

void func_000b6ba8(void);
u16 func_000bc464(u16 k);

void func_000b6d88(void) {
    s32 i;
    g_army_org_workspace[0x9D] = 0;
    g_army_org_workspace[0x1DFF] = 0;
    for (i = 0; i < 8; i++) {
        (g_army_org_workspace + i)[0x1E00] = 0;
        (g_army_org_workspace + i)[0x1DF6] = 0;
        (g_army_org_workspace + i)[0x1DEE] = 0;
        if (func_000bc464(i)) {
            u8 *st = g_army_org_workspace;
            u8 n = st[0x1DFF];
            st[0x1DFF] = n + 1;
            st[n + 0x1E00] = i + 1;
        }
    }
    g_army_org_workspace[0x1DFE] = 3;
    g_army_org_workspace[0x9B] = 0;
    g_army_org_workspace[0x9A] = 0;
    ARMY_ORG_WORKSPACE->field_1DED = func_000bc464((g_army_org_workspace + g_army_org_workspace[0x9D])[0x1E00] - 1);
    (*(s16 *)((u8 *)(g_army_org_workspace) + (0x1BDA))) = 0;
    (*(s16 *)((u8 *)(g_army_org_workspace) + (0x1BDC))) = 0;
    (*(s16 *)((u8 *)(g_army_org_workspace) + (0x1BDE))) = 8;
    (*(s16 *)((u8 *)(g_army_org_workspace) + (0x1BE0))) = ARMY_ORG_WORKSPACE->field_1DED - 1;
    func_000b6ba8();
}
