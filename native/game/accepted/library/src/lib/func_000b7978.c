#include "game/army_org.h"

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

void func_000b7978(u16 sa, u16 a, u16 sb, u16 b) {
    u8 moved = 0;
    u8 *pa;
    u8 *pb;
    ArmyOrgSquad *row;
    u8 t;
    if (a >= 9) {
        pa = g_army_org_workspace + (a + 0x1A21);
    } else {
        row = &ARMY_ORG_WORKSPACE->squads[sa];
        pa = &row->members[a];
        if (row->leader == a) {
            row->leader = b;
            moved = 1;
        }
    }
    if (b >= 9) {
        pb = g_army_org_workspace + (b + 0x1A21);
    } else {
        row = &ARMY_ORG_WORKSPACE->squads[sb];
        pb = &row->members[b];
        if (!moved && row->leader == b) {
            row->leader = a;
        }
    }
    if (*pb == 0xFF) {
        *pb = *pa;
        *pa = 0xFF;
    } else {
        t = *pa;
        *pa = *pb;
        *pb = t;
    }
    ClearMemberFlag4(sa);
    ClearMemberFlag4(sb);
    func_000b3210(sa);
    func_000b3210(sb);
}
