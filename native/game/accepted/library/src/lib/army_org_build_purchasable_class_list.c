#include "game/army_org.h"

extern s32 g_player_goth;
extern u8 g_class_change_table[];
extern u8 g_unlocked_class_flags[];
extern u8 D_801EF370[];
void army_org_count_class_change_availability(void);
s32 func_000bf88c(u8 x);
s32 army_org_get_class_equipment_set_price(u8 x);

void army_org_build_purchasable_class_list(void) {
    s32 i;
    u16 *p;
    s32 n;
    u16 e;
    army_org_count_class_change_availability();
    i = 0;
    p = (u16 *)g_class_change_table;
    n = 0x10;
    while ((e = *p++) != 0xFFFF) {
        if ((e & 0x8000) && (g_unlocked_class_flags[i / 8] & D_801EF370[i % 8])) {
            u8 id = i;
            *(u16 *)&ARMY_ORG_WORKSPACE->list_entries[n] = id;
            if ((u32)g_player_goth < (u32)army_org_get_class_equipment_set_price(id) || (u8)func_000bf88c(id) != 0) {
                *(u16 *)&ARMY_ORG_WORKSPACE->list_entries[n] |= 0x80;
            }
            n++;
        }
        i++;
    }
    *(u16 *)&ARMY_ORG_WORKSPACE->list_entries[n] = 0;
    (*(u16 *)((u8 *)(g_army_org_workspace) + (0x1BFC))) = n - 0x10;
}
