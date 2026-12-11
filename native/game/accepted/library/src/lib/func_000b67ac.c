#include "game/army_org.h"

void func_000b4bb8(void);
void func_000b48f0(s32 a, s32 b, s32 c);
u8 *D_801CC410(s32 id);
void bzero(void *p, s32 n);
extern u8 D_80190F81;

static inline void show_org_message(s32 a) {
    u8 *st = g_army_org_workspace;
    s32 f;
    if (st[0x98] == 0 || st[0x99] == 1) {
        f = 1;
    } else {
        f = 0;
    }
    func_000b48f0(a, f, 1);
}

u16 func_000bc258(void);
extern s32 D_801939DC;

void func_000b67ac(void) {
    switch ((*(s16 *)((u8 *)(g_army_org_workspace) + (0x122)))) {
        case 0:
            bzero(ARMY_ORG_WORKSPACE->list_entries, sizeof(ARMY_ORG_WORKSPACE->list_entries));
            ARMY_ORG_WORKSPACE->field_1DED = func_000bc258();
            if (D_80190F81 == 0) {
                (*(s16 *)((u8 *)(g_army_org_workspace) + (0x122))) = 99;
                show_org_message(0x40009);
            } else if (ARMY_ORG_WORKSPACE->field_1DED == 0) {
                (*(s16 *)((u8 *)(g_army_org_workspace) + (0x122))) = 99;
                show_org_message(0x4000E);
            } else {
                (*(s16 *)((u8 *)(g_army_org_workspace) + (0x122)))++;
            }
            break;
        case 1:
            if (ARMY_ORG_WORKSPACE->field_1DED > D_80190F81) {
                D_801939DC = army_org_replenish_soldiers_from_reserve(g_army_org_workspace);
                (*(s16 *)((u8 *)(g_army_org_workspace) + (0x122)))++;
                show_org_message(0x4001A);
            } else {
                D_801939DC = army_org_replenish_soldiers_from_reserve(g_army_org_workspace);
                (*(s16 *)((u8 *)(g_army_org_workspace) + (0x122)))++;
                show_org_message(0x40031);
            }
            break;
        case 2:
            if (D_801CC410(0x100) == ((void *)0)) {
                (*(s16 *)((u8 *)(g_army_org_workspace) + (0x122))) = 99;
            }
            break;
        case 99:
            func_000b4bb8();
            break;
    }
}
