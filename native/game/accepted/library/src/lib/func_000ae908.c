#include "game/army_org.h"
#include "game/ovl01_sprite.h"

void *func_000016C4(void *ptr);
void func_00019e10(void);
extern u8 D_801939D8;
extern u8 D_801939D0;
extern u8 D_801936E0;
void D_80197DB8(void);
void func_000c1d68(void);
void D_80221CB8(void);

void func_000ae908(void) {
    func_00019e10();
    D_801939D8 = 0;
    *(s16 *)(g_army_org_workspace + 0x120) = -1;
    func_000016C4((*(void * *)((u8 *)(g_army_org_workspace) + (0x58))));
    func_000016C4((*(void * *)((u8 *)(g_army_org_workspace) + (0x4C))));
    func_000016C4((*(void * *)((u8 *)(g_army_org_workspace) + (0x48))));
    func_000016C4((*(void * *)((u8 *)(g_army_org_workspace) + (0x28))));
    func_000016C4((*(void * *)((u8 *)(g_army_org_workspace) + (0x24))));
    func_000016C4((*(void * *)((u8 *)(g_army_org_workspace) + (0x20))));
    func_000016C4((*(void * *)((u8 *)(g_army_org_workspace) + (0x60))));
    func_000016C4((*(void * *)((u8 *)(g_army_org_workspace) + (0x5C))));
    func_000016C4((*(void * *)((u8 *)(g_army_org_workspace) + (0x1C))));
    func_000016C4((*(void * *)((u8 *)(g_army_org_workspace) + (0x18))));
    func_000016C4((*(void * *)((u8 *)(g_army_org_workspace) + (0x14))));
    func_000016C4((*(void * *)((u8 *)(g_army_org_workspace) + (0x10))));
    func_000016C4((*(void * *)((u8 *)(g_army_org_workspace) + (0x2C))));
    func_000016C4((*(void * *)((u8 *)(g_army_org_workspace) + (0xC))));
    func_000016C4((*(void * *)((u8 *)(g_army_org_workspace) + (0x30))));
    if ((*(void * *)((u8 *)(g_army_org_workspace) + (0x34))) != ((void *)0)) {
        func_000016C4((*(void * *)((u8 *)(g_army_org_workspace) + (0x34))));
    }
    if ((*(void * *)((u8 *)(g_army_org_workspace) + (0x38))) != ((void *)0)) {
        func_000016C4((*(void * *)((u8 *)(g_army_org_workspace) + (0x38))));
    }
    func_000016C4((*(void * *)((u8 *)(g_army_org_workspace) + (0x3C))));
    if ((*(void * *)((u8 *)(g_army_org_workspace) + (0x40))) != ((void *)0)) {
        func_000016C4((*(void * *)((u8 *)(g_army_org_workspace) + (0x40))));
    }
    if ((*(void * *)((u8 *)(g_army_org_workspace) + (0x44))) != ((void *)0)) {
        func_000016C4((*(void * *)((u8 *)(g_army_org_workspace) + (0x44))));
    }
    if ((*(void * *)((u8 *)(g_army_org_workspace) + (0x50))) != ((void *)0)) {
        func_000016C4((*(void * *)((u8 *)(g_army_org_workspace) + (0x50))));
    }
    if ((*(void * *)((u8 *)(g_army_org_workspace) + (0x54))) != ((void *)0)) {
        func_000016C4((*(void * *)((u8 *)(g_army_org_workspace) + (0x54))));
    }
    func_000016C4((*(void * *)((u8 *)(g_army_org_workspace) + (0x8))));
    func_000016C4((*(void * *)((u8 *)(g_army_org_workspace) + (0x4))));
    func_000016C4((*(void * *)((u8 *)(g_army_org_workspace) + (0x68))));
    func_000016C4((*(void * *)((u8 *)(g_army_org_workspace) + (0x6C))));
    D_80199E00((*(void * *)((u8 *)(g_army_org_workspace) + (0x24F0))));
    D_80199E00((*(void * *)((u8 *)(g_army_org_workspace) + (0x24F4))));
    D_80197DB8();
    func_000c1d68();
    func_000016C4((*(void * *)((u8 *)(g_army_org_workspace) + (0x0))));
    func_000016C4(g_army_org_workspace);
    g_army_org_workspace = ((void *)0);
    D_801939D0 = 0;
    if (D_801936E0 != 0) {
        D_80221CB8();
    }
}
