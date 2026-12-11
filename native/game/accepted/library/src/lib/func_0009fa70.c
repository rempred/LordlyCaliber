#include "game/army_org_panel_draw.h"
#include "game/army_org_selection_list.h"
#include "game/character_equipment_preview.h"
#include "game/combat_draw_commands.h"

extern u8 D_801EE868[];
u16 func_000bb3d8(s32 table_mode, u8 character_index, u8 slot);
s32 func_000bf228(s32 equipment_id);
void memset_00023780(void *destination, s32 count);

enum { EQUIPMENT_SLOTS = 4 };

static inline s32 equipment_range_present(const u16 *begin, const u16 *end, s32 count)
{
    return end && count > 0 && end - begin >= count;
}

static inline void load_equipment_tile(u16 item)
{
    u8 *bank;
    u16 tile = item - 1;
    CombatDrawCommand *image = g_display_list_cursor;
    image->first = 0xFD500000;
    bank = *(u8 **)(g_army_org_workspace + 0x18);
    g_display_list_cursor = image + 1;
    image->second = (u32)(bank + ((u32)tile * 256 + 512));
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0707F400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5480400, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x0003C03C);
}

static inline void draw_class_slot(s32 left, s32 top, u32 equipment_id)
{
    load_equipment_tile(equipment_id);
    func_00087200(left, top, 0x1B);
}

void func_0009fa70(s32 unused, s32 window_address, u8 layer)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_address;
    u16 defaults[EQUIPMENT_SLOTS];
    u16 equipment[2 * EQUIPMENT_SLOTS];
    s16 alpha;
    s32 x;
    s32 y;
    s32 slot_index;
    u8 *state;
    s32 member;

    alpha = ((ArmyOrgWindow *)((u8 *)window + layer * sizeof(window->alpha)))->alpha;
    if (alpha == 0) {
        return;
    }

    x = window->current[0];
    y = window->current[1];
    army_org_panel_set_alpha(alpha);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EE868);
    func_00087b30(ARMY_ORG_PANEL_ASSETS->palette + 0x3E0, ARMY_ORG_PANEL_ASSETS->image + 0x34C8, 16, 16, 2);
    slot_index = 0;
    do {
        func_00087200((x + 6) + ((slot_index & 1) * 0x16),
                      (y + 0x0A) + ((slot_index / 2) * 0x16),
                      0x13);
        slot_index++;
    } while (slot_index < EQUIPMENT_SLOTS);

    state = g_army_org_workspace;
    if (state[0x60C] == 0) {
        return;
    }

    {
        u8 selected_member = (u8)((ArmyOrgSelection *)state)->member;
        memset_00023780(equipment, EQUIPMENT_SLOTS * sizeof(*equipment));
        member = selected_member;
        if (equipment_range_present(equipment + EQUIPMENT_SLOTS, equipment + 2 * EQUIPMENT_SLOTS, EQUIPMENT_SLOTS)) {
            u8 member_index = member;
            slot_index = 0;
            do {
                s32 next = slot_index + 1;
                u8 slot = next;
                u16 stored;
                u16 item;
                stored = func_000bb3d8(0, member_index, slot);
                equipment[slot_index] = stored;
                item = army_org_get_character_equipment(0, member_index, slot);
                equipment[slot_index + EQUIPMENT_SLOTS] = item;
                if (equipment[slot_index] == item) {
                    equipment[slot_index + EQUIPMENT_SLOTS] = 0;
                }
                slot_index = next;
            } while (slot_index < EQUIPMENT_SLOTS);
        }
    }

    {
        u8 *menu = g_army_org_workspace;
        {
            u32 palette = ((u32 *)menu)[6];
            COMBAT_DRAW_PAIR(0xFD100000, palette);
        }
        COMBAT_DRAW_PAIR(0xE8000000, 0);
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
        COMBAT_DRAW_PAIR(0xE6000000, 0);
        COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
        COMBAT_DRAW_PAIR(0xE7000000, 0);

        if (menu[0x5E9] == 0xFF) {
            return;
        }

        {
            u8 selection = menu[0x5E9];

            for (slot_index = 0; slot_index < EQUIPMENT_SLOTS; slot_index++) {
                u32 equipment_id = g_army_org_default_equipment_getters[slot_index](selection, selection);

                if ((u16)equipment_id != 0) {
                    draw_class_slot(((slot_index & 1) * 22) + x + 6, ((slot_index / 2) * 22) + y + 10, equipment_id);
                }
                defaults[slot_index] = equipment_id;
            }
        }

    }
    for (slot_index = 0; slot_index < EQUIPMENT_SLOTS; slot_index++) {
        u16 *slot = &defaults[slot_index];

        if (*slot != 0) {
            s32 inventory_index = inventory_find_equipment_index(*slot) & 0xFFFF;
            s32 available = 0;
            s32 scan;

            if (inventory_index != EQUIPMENT_INVENTORY_NOT_FOUND) {
                available = g_equipment_inventory[inventory_index].equipped_count
                         < g_equipment_inventory[inventory_index].total_count;
            }

            for (scan = 0; scan < 2 * EQUIPMENT_SLOTS; scan++) {
                if (*slot == equipment[scan]) {
                    available++;
                    break;
                }
            }

            if ((u8)available == 0
                    && (*(u16 *)(g_army_org_workspace + 0x12C) & 0x10)) {
                if (func_000bf228(*slot) & 0xFF) {
                    u8 *icon = *(u8 **)(g_army_org_workspace + 0x64);
                    func_00087b30(icon + 0x240,
                                  icon + 0xB8D8,
                                  0x10, 9, 2);
                    func_00087200((x + 5) + ((slot_index & 1) * 0x16),
                                  (y + 0x12) + ((slot_index / 2) * 0x16),
                                  0x65);
                } else {
                    u8 *icon = *(u8 **)(g_army_org_workspace + 0x64);
                    func_00087b30(icon + 0x220,
                                  icon + 0xB868,
                                  0x20, 7, 2);
                    func_00087200((x + 4) + ((slot_index & 1) * 0x16),
                                  (y + 0x14) + ((slot_index / 2) * 0x16),
                                  0x5A);
                }
            }
        }
    }
}
