#include "game/army_org.h"

extern s32 army_org_get_squad_movement_type(s32);
void func_000b3210(s32 sq);

static inline void ClearMemberFlag4(u16 sq) {
    s32 i;
    for (i = 0; i < 9; i++) {
        s32 o;
        u8 m;
        o = sq * sizeof(ArmyOrgSquad);
        m = ((ArmyOrgWorkspace *)(g_army_org_workspace + o + i))->squads[0].members[0];
        if (m != 0xFF) {
            o = m * sizeof(ArmyOrgMember);
            ((ArmyOrgWorkspace *)(g_army_org_workspace + o))->members[0].flags &= ~4;
        }
    }
}

void func_000b7b5c(s32 sq, s32 a, s32 b) {
    ArmyOrgSquad *s = &ARMY_ORG_WORKSPACE->squads[(u16)sq];
    ArmyOrgSquad *pb = (ArmyOrgSquad *)((u8 *)s + (u16)b);
    u8 t = pb->members[0];
    if (t == 0xFF) {
        ArmyOrgSquad *pa = (ArmyOrgSquad *)((u8 *)s + (u16)a);
        pb->members[0] = pa->members[0];
        pa->members[0] = 0xFF;
    } else {
        ArmyOrgSquad *pa = (ArmyOrgSquad *)((u8 *)s + (u16)a);
        u8 x = pa->members[0];
        pa->members[0] = t;
        pb->members[0] = x;
    }
    if (s->leader == (u16)a) {
        s->leader = b;
    } else if (s->leader == (u16)b) {
        s->leader = a;
    }
    ClearMemberFlag4(sq);
    s->field_1D = army_org_get_squad_movement_type((u16)sq);
    func_000b3210((u16)sq);
}
