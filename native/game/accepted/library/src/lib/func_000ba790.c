#include "game/army_org.h"

typedef struct ListMenu {
    u16 page;
    u16 unk02;
    u16 h4;
    u16 cur;
    u16 unk08;
    u16 hA;
    u16 unk0C;
    u16 top;
    u8 unk10[9];
    u8 mode;
} ListMenu;

void func_000ba790(ListMenu *m) {
    if (m->page == 0) {
        m->page = 2;
    }
    if (m->page == 4) {
        s32 n = ARMY_ORG_WORKSPACE->legion_count;
        if (n == 0) {
            m->page = 3;
            m->cur = 0;
            m->top = 0;
        } else if (m->cur >= n) {
            m->cur = n - 1;
        }
    }
    if (m->page == 3) {
        ArmyOrgWorkspace *b = ARMY_ORG_WORKSPACE;
        s32 n = b->independent_squads;
        if (n == 0) {
            if (m->mode == 2 && b->legion_count != 0) {
                m->page = 4;
                m->cur = 0;
                m->top = 0;
                (*(u16 *)((u8 *)(b) + (0x198))) = 0;
            } else {
                m->page = 2;
                m->cur = 0;
                m->top = 0;
            }
        } else if (m->cur >= n) {
            m->cur = n - 1;
        }
    }
    if (m->page == 2) {
        ArmyOrgWorkspace *b = ARMY_ORG_WORKSPACE;
        if (m->cur > b->free_members) {
            m->cur = b->free_members;
        }
    }
    m->hA = m->h4 = (*(u16 *)((u8 *)(g_army_org_workspace) + (0x182))) = m->page;
}
