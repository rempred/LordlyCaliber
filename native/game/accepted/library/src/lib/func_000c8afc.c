#include "game/army_org.h"

void army_org_play_sound_effect(s32 k);
s32 func_000b246c(void);
void army_org_play_sound_effect(s32 se);
void func_000c890c(s32 l);
void func_000c8afc(s32 selection) {
    u16 old = (*(u16 *)((u8 *)(g_army_org_workspace) + (0x19A)));
    s32 d = func_000b246c();
    if (d >= 0) {
        switch (d) {
            case 0:
                if ((*(u16 *)((u8 *)(g_army_org_workspace) + (0x19A))) >= 3) {
                    (*(u16 *)((u8 *)(g_army_org_workspace) + (0x19A))) -= 3;
                }
                break;
            case 1:
                if ((*(u16 *)((u8 *)(g_army_org_workspace) + (0x19A))) < 6) {
                    (*(u16 *)((u8 *)(g_army_org_workspace) + (0x19A))) += 3;
                }
                break;
            case 2:
                if ((u16)((*(u16 *)((u8 *)(g_army_org_workspace) + (0x19A))) % 3) != d) {
                    (*(u16 *)((u8 *)(g_army_org_workspace) + (0x19A)))++;
                }
                break;
            case 3:
                if ((u16)((*(u16 *)((u8 *)(g_army_org_workspace) + (0x19A))) % 3) != 0) {
                    (*(u16 *)((u8 *)(g_army_org_workspace) + (0x19A)))--;
                }
                break;
        }
        if (old != (*(u16 *)((u8 *)(g_army_org_workspace) + (0x19A)))) {
            army_org_play_sound_effect(2);
        }
    }
    func_000c890c(selection);
}
