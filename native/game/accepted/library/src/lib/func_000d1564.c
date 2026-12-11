#include "game/army_org.h"

typedef struct {
    u16 cur;
    u16 top;
    u16 page;
    u16 total;
} ListD03;
extern u16 g_equipment_inventory[][2];
u16 army_org_get_character_equipment(s32, s32, s32);
u16 army_org_get_default_equipment_slot(s32 a, u8 item, u8 c);
u16 func_000bc718(u16);

void func_000d1564(u8 item) {
    u16 sel;
    ListD03 *l;
    s32 i;
    if ((item == 0) | (item >= 100)) {
        sel = 0;
        (*(s32 *)((u8 *)(g_army_org_workspace) + (0x24FC))) = 0;
        ARMY_ORG_WORKSPACE->field_1DED = 1;
    } else {
        sel = army_org_get_character_equipment(0, item, g_army_org_workspace[0x1E21]);
        if (sel == 0) {
            (*(s32 *)((u8 *)(g_army_org_workspace) + (0x24FC))) = 0;
            ARMY_ORG_WORKSPACE->field_1DED = 1;
        } else {
            (*(s32 *)((u8 *)(g_army_org_workspace) + (0x24FC))) = army_org_get_default_equipment_slot(0, item, g_army_org_workspace[0x1E21]);
            ARMY_ORG_WORKSPACE->field_1DED = func_000bc718(sel);
        }
    }
    l = (ListD03 *)(g_army_org_workspace + 0x1BDA);
    l->page = 4;
    l->total = ARMY_ORG_WORKSPACE->field_1DED - 1;
    for (i = 0; i < l->total; i++) {
        if (sel == g_equipment_inventory[*(u16 *)&ARMY_ORG_WORKSPACE->list_entries[i]][0]) {
            break;
        }
    }
    l->cur = i;
    if (i < l->page) {
        l->top = 0;
    } else if (l->total - l->page < i) {
        l->top = l->total - l->page + 1;
    } else {
        l->top = i;
    }
}
