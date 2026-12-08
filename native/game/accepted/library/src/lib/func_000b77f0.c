#include "game/army_org.h"

extern u16 g_player_soldier_hp_table[];
extern u8 D_80191010[];
extern u8 D_80190F81;
u16 func_000b86f8(u8 i);
u16 func_000baad4(void);

void func_000b77f0(u16 id) {
    if (id != 0xFF) {
        if (id >= 100) {
            u16 r = func_000b86f8(id);
            s32 o = id * sizeof(ArmyOrgMember);
            *(u16 *)((u8 *)g_player_soldier_hp_table + o) = 0;
            D_80191010[id] = 0;
            D_80190F81 += r;
            ((ArmyOrgWorkspace *)(g_army_org_workspace + o))->members[0].flags = 0;
        }
        {
            s32 o = id * sizeof(ArmyOrgMember);
            if (((ArmyOrgWorkspace *)(g_army_org_workspace + o))->members[0].flags & 8) {
                ARMY_ORG_WORKSPACE->free_members++;
            }
            ((ArmyOrgWorkspace *)(g_army_org_workspace + o))->members[0].flags = 0;
        }
        func_000baad4();
    }
}
