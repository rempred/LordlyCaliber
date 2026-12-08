#include "game/army_org.h"

extern u8 D_801EF474[];
extern s8 D_801EF480[];
unsigned char D_8016DE1C(int, int);
extern u8 D_80193BC0_copy[][0x38];

u8 func_000c2650(u8 m) {
    s32 n = 0;
    s32 k;
    u8 pos = g_army_org_workspace[0x19B];
    ArmyOrgSquad *q = &ARMY_ORG_WORKSPACE->squads[*(u16 *)((u8 *)(g_army_org_workspace) + (0x18C))];
    for (k = 0; k < 8; k++) {
        if ((D_801EF474[pos] >> k) & 1) {
            u8 c = q->members[pos + D_801EF480[k]];
            if ((c != 0xFF) & (c != m)) {
                u8 *u = D_80193BC0_copy[0];
                if (c < 100) {
                    u = D_80193BC0_copy[c];
                }
                if ((unsigned char)D_8016DE1C((unsigned char)(u[0x11]),(unsigned char)(u[0x12])) == 2) {
                    n++;
                    break;
                }
            }
        }
    }
    return n;
}
