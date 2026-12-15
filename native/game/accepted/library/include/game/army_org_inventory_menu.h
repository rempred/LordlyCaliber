#ifndef OB64_GAME_ARMY_ORG_INVENTORY_MENU_H
#define OB64_GAME_ARMY_ORG_INVENTORY_MENU_H

#include "game/army_org.h"
#include "game/army_org_list_cursor.h"
#include "game/character_equipment_preview.h"

typedef struct {
    u16 field00;
    u8 field02, field03;
} ScenarioInventory;
extern ScenarioInventory g_item_inventory[];
void army_org_set_help_message(s32 message);
void army_org_reset_menu_after_action(void);
void func_000cc2ac(s32 direction);
u16 army_org_handle_list_input(s16 *selection);
void army_org_scroll_list_window(s16 *selection);

typedef struct {
    u8 pad_000[0x9D];
    u8 active_tab;
    u8 pad_09E[0x122 - 0x9E];
    s16 menu_phase;
    u8 pad_124[0x1BDA - 0x124];
    s16 selection;
    u8 pad_1BDC[0x1BE2 - 0x1BDC];
    s16 saved_selection;
    u8 pad_1BE4[0x1BEE - 0x1BE4];
    u16 row_indices[255];
    u8 pad_1DEC[0x1E00 - 0x1DEC];
    u8 categories[16];
} ArmyOrgInventoryMenuState;

#define MENU_PHASE (((ArmyOrgInventoryMenuState *)g_army_org_workspace)->menu_phase)
#define SELECTION(base) (((ArmyOrgInventoryMenuState *)(base))->selection)
#define SAVED_SELECTION(base) (((ArmyOrgInventoryMenuState *)(base))->saved_selection)
#define CATEGORY(base) (((ArmyOrgInventoryMenuState *)(base))->categories[((ArmyOrgInventoryMenuState *)(base))->active_tab])
#define ROW_INDEX(base, index) (((ArmyOrgInventoryMenuState *)(base))->row_indices[(index)])

static inline void show_inventory_entry(u16 index)
{
    if (CATEGORY(g_army_org_workspace) >= 7) {
        army_org_set_help_message(g_item_inventory[index].field00 | 0x140000);
    } else {
        army_org_set_help_message(g_equipment_inventory[index].equipment_id | 0x130000);
    }
}

#endif
