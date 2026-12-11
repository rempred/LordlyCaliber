#include "game/army_org_draw_calls.h"
#include "game/army_org_panel_draw.h"

extern u8 D_801EE868[];

static inline void load_item_colors(void)
{
    CombatDrawCommand *mode = g_display_list_cursor;
    u8 *bank;
    mode->first = 0xE3001001;
    mode->second = 0x8000;
    bank = *(u8 **)(g_army_org_workspace + 0x1C);
    g_display_list_cursor = mode + 1;
    {
        CombatDrawCommand *image = g_display_list_cursor;
        image->second = (u32)bank;
        g_display_list_cursor = image + 1;
        image->first = 0xFD100000;
        COMBAT_DRAW_PAIR(0xE8000000, 0);
    }
}

static inline void load_item_texture(u16 item)
{
    u8 *bank;
    u16 tile = item - 1;
    CombatDrawCommand *image = g_display_list_cursor;
    image->first = 0xFD500000;
    bank = *(u8 **)(g_army_org_workspace + 0x1C);
    g_display_list_cursor = image + 1;
    image->second = (u32)(bank + ((u32)tile * 256 + 512));
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0707F400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5480400, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x0003C03C);
}

void func_0008e3a4(u16 squad_index, s32 x, s32 y)
{
    ArmyOrgSquad *squad = &ARMY_ORG_WORKSPACE->squads[squad_index];
    s32 slot;
    s32 icon_x;
    s32 icon_y;
    s32 column_x, offset;
    s32 count;

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EE868);
    func_00087b30(ARMY_ORG_PANEL_ASSETS->palette + 0x3E0,
                  ARMY_ORG_PANEL_ASSETS->image + 0x34C8, 16, 16, 2);
    count = ARMY_ORG_WORKSPACE->squads[squad_index].item_count;
    for (slot = 0; slot < count; slot++) {
        column_x = (slot % 5) * 17;
        if (slot < 5) {
            offset = column_x + 8;
            icon_x = x + offset;
        } else {
            offset = column_x - 11;
            icon_x = x + offset;
        }

        if (slot < 5) {
            func_00087200(icon_x, y, 19);
        } else {
            func_00087200(icon_x, y + 17, 19);
        }
    }
    load_item_colors();
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    for (slot = 0; slot < count; slot++) {
        if (squad->items[slot] != 0) {
            s32 column_index = slot - (slot / 5) * 5;
            column_x = column_index * 16;
            column_x += column_index;
            if (slot < 5) {
                offset = column_x + 8;
                icon_x = x + offset;
            } else {
                offset = column_x - 11;
                icon_x = x + offset;
            }
            icon_y = y;
            if (slot >= 5) {
                icon_y = y + 17;
            }

            load_item_texture(squad->items[slot]);
            func_00087200(icon_x, icon_y, 0x1B);
        }
    }
}
