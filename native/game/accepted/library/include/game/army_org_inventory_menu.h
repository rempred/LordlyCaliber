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

#define MENU_PHASE (*(s16 *)(g_army_org_workspace + 0x122))
#define SELECTION(base) (*(s16 *)((base) + 0x1BDA))
#define SAVED_SELECTION(base) (*(s16 *)((base) + 0x1BE2))
#define CATEGORY(base) (((base) + (base)[0x9D])[0x1E00])
#define ROW_INDEX(base, index) (*(u16 *)((base) + (index) * 2 + 0x1BEE))

static inline void show_inventory_entry(u16 index)
{
    if (CATEGORY(g_army_org_workspace) >= 7) {
        army_org_set_help_message(g_item_inventory[index].field00 | 0x140000);
    } else {
        army_org_set_help_message(g_equipment_inventory[index].equipment_id | 0x130000);
    }
}

#endif
