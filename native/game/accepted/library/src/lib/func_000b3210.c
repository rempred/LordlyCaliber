#include "game/army_org.h"

void func_000b3210(s32 sq) {
    u8 *p = (u8 *)&ARMY_ORG_WORKSPACE->squads[sq];
    s32 i;
    for (i = 0; i < 15; i++) {
        ((ArmyOrgSquad *)(p + i))->reserved_0E[0] = (i < 9) ? 0xF : 0;
    }
    for (i = 0; i < 9; i++) {
        if (((ArmyOrgSquad *)p)->members[i] != 0xFF && ((ArmyOrgWorkspace *)(g_army_org_workspace + (((ArmyOrgSquad *)p)->members[i] << 1)))->members[0].kind == 3) {
            ((ArmyOrgSquad *)p)->reserved_0E[i] = 0xF;
            if (i < 6) {
                p[i + 0x17] |= 3;
                switch (i % 3) {
                    case 0:
                        p[i + 0x18] |= 1;
                        p[i + 0xF] |= 5;
                        break;
                    case 1:
                        p[i + 0x18] |= 1;
                        p[i + 0x16] |= 2;
                        p[i + 0xD] |= 0xA;
                        p[i + 0xF] |= 5;
                        break;
                    case 2:
                        p[i + 0x16] |= 2;
                        p[i + 0xD] |= 0xA;
                        break;
                }
            }
            if (i >= 3) {
                p[i + 0xB] &= 3;
                switch (i % 3) {
                    case 0:
                        p[i + 0xC] &= 0xB;
                        break;
                    case 1:
                        p[i + 0xC] &= 0xB;
                        p[i + 0xA] &= 7;
                        break;
                    case 2:
                        p[i + 0xA] &= 7;
                        break;
                }
            }
        }
    }
}
