#include "game/army_org_menu_panel.h"
#include "game/army_org_selection_list.h"
#include "game/battle_clash.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"

extern u8 D_060047A0[], D_801EEE74[], D_801EEEC0[];
extern void *D_801EE4EC[], *D_801EE4C4[];
void func_0008d66c(u8 index, s32 x, s32 y);
void func_0008b234(s32 x, s32 y, s32 alpha);
void func_0008ecd0(u8 index, s32 x, s32 y, s32 alpha);
void func_0008f0d8(s32 index, s32 x, s32 y, s32 alpha);

/* Keep the statement form so KMC preserves the selected member across panel draws. */
#define LOAD_SELECTED_MEMBER(result, squad_index, slot) \
    do { (result) = ARMY_ORG_WORKSPACE->squads[(squad_index)].members[(slot)]; } while (0)

#define DRAW_PANEL_HEADING(text, left, top) \
    do { func_0004ef34((text), (left) + 4, (top) + 4); } while (0)

static inline void load_panel_numbers(void)
{
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047A0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(ARMY_ORG_PANEL_ASSETS->image + 0x948));
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF200);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400800, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x000FC0FC);
}

#define WINDOW_ALPHA(w, page) (*(s16 *)((u8 *)(w) + ARMY_ORG_OFFSETOF(ArmyOrgWindow, alpha) + (page) * 2))

static inline void draw_legion_summary(s32 x, s32 y, ArmyOrgLegion *legion, s32 character)
{
    s32 left, top;

    load_panel_numbers();
    left = x + 4;
    top = y + 4;
    func_00087200(left, top, 8);
    func_00087200(x + 34, top, 0);
    func_000885a8(x + 52, top, legion->number & 0x7F, 1);
    func_00087200(x + 90, y + 3, 6);
    func_00088b10(x + 124, top, legion->field_0B, 2);
    func_00087200(x + 6, y + 18, 5);
    func_0008d66c(legion->field_0A, x + 111, y + 30);
    func_00087b30(ARMY_ORG_PANEL_ASSETS->palette + 0x360, ARMY_ORG_PANEL_ASSETS->image + (legion->field_07 * 128 + 0x11C8), 16, 16, 2);

    func_00087200(left, y + 28, 0x21);
    func_0004ef34(g_player_character_records[character].record.name, x + 44, y + 13);
    func_0004ef34(D_801EE4C4[legion->field_07], x + 22, y + 28);
}

void func_000a0560(s32 unused, s32 window_address, u8 page)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_address;
    s16 alpha = WINDOW_ALPHA(window, page);
    s32 x = window->current[0], y = window->current[1];
    ArmyOrgSelection *selection;
    ArmyOrgLegion *legion;
    s32 cursor, formation_slot, legion_slot;
    u16 view, mode;
    u32 alternate;
    u16 *selection_page;
    s32 character;
    u8 squad;
    s32 selection_index;
    s32 soldier_top;

    if (alpha == 0) {
        return;
    }
    army_org_panel_set_alpha(alpha);
    selection = (ArmyOrgSelection *)g_army_org_workspace;
    selection_page = &selection->lists[0].page;
    if (window->id != 1) {
        u16 frame_mode = window->mode;
        alternate = (page != 0);
        if (!((frame_mode >> 1 & 1) & alternate)) {
            goto current_selection;
        }
    }
    cursor = selection->lists[0].previous_cursor;
    view = selection->lists[0].previous_page;
    mode = selection->lists[0].previous_mode;
    formation_slot = *(u16 *)((u8 *)selection + 0x1A2);
    legion_slot = *(u16 *)((u8 *)selection + 0x1A0);
    goto dispatch;
current_selection:
    cursor = selection->lists[0].cursor;
    view = *(u16 *)((u8 *)selection + 0x182);
    mode = selection->lists[0].mode;
    formation_slot = selection->formation_slot;
    legion_slot = selection->legion_slot;
dispatch:
    switch (view) {
    case 0:
        func_0004ef34(D_801EEE74, x + 4, y + 4);
        break;
    case 1:
        DRAW_PANEL_HEADING(D_801EEEC0, x, y);
        break;
    case 6: {
        ArmyOrgSelection *lookup = (ArmyOrgSelection *)g_army_org_workspace;
        if (*(u16 *)((u8 *)lookup + 0xA4) & 4) {
            character = ARMY_ORG_EMPTY_SLOT;
            switch (*selection_page) {
            case 3:
                squad = lookup->squad_indices[cursor];
                LOAD_SELECTED_MEMBER(character, squad, lookup->formation_slot);
                break;
            case 4:
                squad = ARMY_ORG_WORKSPACE->legions[lookup->legion_indices[cursor]].squads[lookup->legion_slot];
                if (squad < 0x80) {
                    LOAD_SELECTED_MEMBER(character, squad, lookup->formation_slot);
                }
                break;
            }
            goto draw_member;
        }
    }
        /* Fall through to the member list. */
    case 2:
        character = ((ArmyOrgSelection *)g_army_org_workspace)->member_indices[cursor];
draw_member:
        if ((u8)character != 0) {
            selection_index = (u8)character;
            goto common_member;
        }
        func_0004ef34(D_801EE4EC[0], x + 54, y + 19);
        load_panel_numbers();
        soldier_top = y + 4;
        func_000885a8(x + 8, soldier_top, g_player_soldier_pool.reserve_count, 3);
        func_00087200(x + 32, soldier_top, 7);
        func_000885a8(x + 42, soldier_top, g_player_soldier_pool.total_count, 3);
        func_000885a8(x + 178, soldier_top, 1, 1);
        func_0008d66c(class_get_movement_type(1, 1), x + 237, y + 20);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
        func_00087b30(ARMY_ORG_PANEL_ASSETS->palette + 0x2E0, ARMY_ORG_PANEL_ASSETS->image + 0x27A8, 16, 8, 2);
        func_00087200(x + 168, y + 3, 0x4D);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        break;
    case 3: {
        s32 squad_index;
        selection = (ArmyOrgSelection *)g_army_org_workspace;
        squad_index = selection->squad_indices[cursor];
        if (mode == 1) {
            if (formation_slot < 0x80) {
                selection_index = ARMY_ORG_WORKSPACE->squads[squad_index].members[formation_slot];
                goto common_member;
            }
        } else {
            func_0008ecd0(squad_index, x, y, WINDOW_ALPHA(window, page));
        }
        break;
    }
    case 4:
        selection = (ArmyOrgSelection *)g_army_org_workspace;
        legion = &ARMY_ORG_WORKSPACE->legions[selection->legion_indices[cursor]];
        switch (mode) {
        case 1: {
            s32 member;
            selection_index = legion->squads[legion_slot];
            member = selection_index == ARMY_ORG_EMPTY_SLOT ? ARMY_ORG_EMPTY_SLOT :
                ARMY_ORG_WORKSPACE->squads[selection_index].members[formation_slot];
            selection_index = member;
common_member:
            func_0008f0d8(selection_index, x, y, WINDOW_ALPHA(window, page));
            break;
        }
        case 2:
            func_0008ecd0(legion->squads[legion_slot], x, y, WINDOW_ALPHA(window, page));
            break;
        case 0:
            {
                ArmyOrgSquad *squad_record;
                selection_index = legion->squads[0];
                squad_record = (ArmyOrgSquad *)(g_army_org_workspace +
                    sizeof(ArmyOrgSquad) * selection_index + ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, squads));
                character = squad_record->members[squad_record->leader];
            }
            if (legion->flags & 0x10) {
                func_0008b234(x + 56, y + 12, WINDOW_ALPHA(window, page));
            }
            draw_legion_summary(x, y, legion, character);
            break;
        }
        break;
    }
}
