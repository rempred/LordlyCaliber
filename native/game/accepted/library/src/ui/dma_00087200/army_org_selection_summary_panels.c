/*
 * Army organization window callbacks for Goth, the chosen class and the current roster
 * selection. Each callback draws only when its layer has nonzero alpha.
 *
 * ArmyOrgSelection holds the first list cursor record at +0x134 and the three index lists
 * starting at +0x1A2E. PanelSelection overlays the same workspace to read the live view
 * at +0x182 and the saved slots at +0x1A0 and +0x1A2.
 *
 * When changing the roster layout, check both layers during a selection change. A saved
 * cursor can still select a member through the live formation slots.
 */

#include "game/army_org.h"
#include "game/army_org_class_panel_draw.h"
#include "game/army_org_draw_calls.h"
#include "game/army_org_menu_panel.h"
#include "game/army_org_selection_list.h"
#include "game/battle_clash.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"
#include "game/combat_draw_commands.h"

typedef struct {
    u8 pad0[0xC];
    s32 x;
    s32 y;
    s32 w;
    s32 h;
    u8 pad1C[0xE0 - 0x1C];
    s16 alpha[1];
} WinG87;

typedef struct {
    s16 x, y;
} CellOrigin;

extern const u8 D_801EF890[];
extern const u8 D_801EF894[];

static const u8 s_label_padding[8] = { 0 };

/* OB64 text uses \016 (0x0E) to start the narrow font and \017 (0x0F) to end it.
 * The sequence \020c (0x10 followed by c) inserts a narrow space. */
static const char s_label_type[8] = "Type";
static const char s_label_stats[8] = "Stats";
static const char s_label_element[8] = "Ele.";
static const char s_label_quantity[8] = "Qty.";
static const char s_label_cost[8] = "Cost";
static const char s_label_alpha[8] = "Alpha.";
static const char s_label_number[4] = "No.";
static const char s_label_move_type[16] = "\016Move\0204Type\017";
static const char s_label_level[8] = "Level";
static const char s_label_attack[8] = "Atk.";
static const char s_label_defense[8] = "Def.";
static const char s_label_alignment[8] = "Ali.";
static const char s_label_level_2[8] = "Level";
static const char s_label_class[8] = "Class";
static const char s_label_alignment_2[8] = "Ali.";
static const char s_label_element_2[8] = "Ele.";
static const char s_label_sword[8] = "Sword";
static const char s_label_greatsword[12] = "Greatsword";
static const char s_label_thrusting_sword[16] = "Thrusting Sword";
static const char s_label_1_handed_axe_hammer[24] = "\0161-Handed\020cAxe/Hammer\017";
static const char s_label_2_handed_axe_hammer[24] = "\0162-Handed\020cAxe/Hammer\017";
static const char s_label_short_spear[12] = "Short Spear";
static const char s_label_spear[8] = "Spear";
static const char s_label_whip[8] = "Whip";
static const char s_label_claw[8] = "Claw";
static const char s_label_bow[4] = "Bow";
static const char s_label_mace[8] = "Mace";
static const char s_label_staff[8] = "Staff";
static const char s_label_doll[8] = "Doll";
static const char s_label_small_shield[16] = "Small Shield";
static const char s_label_shield[8] = "Shield";
static const char s_label_light_armor[12] = "Light Armor";
static const char s_label_armor[8] = "Armor";
static const char s_label_full_body_armor[16] = "Full Body Armor";
static const char s_label_robe[8] = "Robe";
static const char s_label_garment[8] = "Garment";
static const char s_label_helm[8] = "Helm";
static const char s_label_headgear[12] = "Headgear";
static const char s_label_spellbook[12] = "Spellbook";
static const char s_label_fan[4] = "Fan";
static const char s_label_accessory[12] = "Accessory";
static const char s_label_expendable[12] = "Expendable:";
static const char s_label_valuable[12] = "Valuable:";
static const char s_label_curative[12] = "Curative";
static const char s_label_supplement[12] = "Supplement";
static const char s_label_other[8] = "Other";
static const char s_label_portable[12] = "Portable";
static const char s_label_treasure[12] = "Treasure";
static const char s_label_dash[4] = "-";
static const char s_label_character[12] = "Character";
static const char s_label_unit[8] = "Unit";
static const char s_label_enemy_unit[12] = "Enemy Unit";
static const char s_label_sleep[8] = "Sleep";
static const char s_label_paralyze[12] = "Paralyze";
static const char s_label_petrify[8] = "Petrify";
static const char s_label_purify[8] = "Purify";
static const char s_label_poison[8] = "Poison";
static const char s_label_all[4] = "All";
static const char s_label_mobile_wall[12] = "Mobile Wall";
static const char s_label_right_ahead[12] = "Right Ahead";
static const char s_label_left_ahead[12] = "Left Ahead";
static const char s_label_grand_arrow[12] = "Grand Arrow";
static const char s_label_wedge_shift[12] = "Wedge Shift";
static const char s_label_dual_wedge[12] = "Dual Wedge";
static const char s_label_funnel_shift[16] = "Funnel Shift";
static const char s_label_wing_shift[12] = "Wing Shift";
static const char s_label_soldier_reserves[20] = "Soldier Reserves";

ArmyOrgPanelPalettes data_000dadd0 = { {
    { 0, 1, 2, 3, 3, 3, 2, 1 },
    { 160, 192, 224, 256, 288, 320, 352, 384 },
    0x0820, 0
} };
CellOrigin D_801EE38C[] = {
    { 0, 0 }, { -19, 6 }, { -38, 12 },
    { 10, 15 }, { -9, 21 }, { -28, 27 },
    { 20, 30 }, { 1, 36 }, { -18, 42 },
};
static u8 s_origin_padding[24] = { 0 };

/* Preserve the label loads around intervening stores in the inventory callbacks. */
s8 *D_801EE3C8[] = {
    (s8 *)s_label_type, (s8 *)s_label_stats, (s8 *)s_label_element,
    (s8 *)s_label_quantity, (s8 *)s_label_cost, (s8 *)s_label_alpha,
};
s8 *D_801EE3E0[] = {
    (s8 *)s_label_number, (s8 *)s_label_move_type, (s8 *)s_label_level,
    (s8 *)s_label_attack, (s8 *)s_label_defense, (s8 *)s_label_alignment,
    (s8 *)s_label_level_2, (s8 *)s_label_class, (s8 *)s_label_alignment_2,
};
s8 *D_801EE404[] = {
    (s8 *)s_label_element_2, (s8 *)s_label_sword, (s8 *)s_label_greatsword,
    (s8 *)s_label_thrusting_sword, (s8 *)s_label_1_handed_axe_hammer, (s8 *)s_label_2_handed_axe_hammer,
    (s8 *)s_label_short_spear, (s8 *)s_label_spear, (s8 *)s_label_whip,
    (s8 *)s_label_claw, (s8 *)s_label_bow, (s8 *)s_label_mace,
    (s8 *)s_label_staff, (s8 *)s_label_doll, (s8 *)s_label_small_shield,
    (s8 *)s_label_shield, (s8 *)s_label_light_armor, (s8 *)s_label_armor,
    (s8 *)s_label_full_body_armor, (s8 *)s_label_robe, (s8 *)s_label_garment,
    (s8 *)s_label_helm, (s8 *)s_label_headgear, (s8 *)s_label_spellbook,
    (s8 *)s_label_fan, (s8 *)s_label_accessory,
};
s8 *D_801EE46C[] = {
    (s8 *)s_label_expendable, (s8 *)s_label_expendable, (s8 *)s_label_expendable,
    (s8 *)s_label_valuable, (s8 *)s_label_valuable,
};
/* D_801EE480 names a boot dispatch entry in a different image. */
s8 *g_army_org_item_category_names[] = {
    (s8 *)s_label_curative, (s8 *)s_label_supplement, (s8 *)s_label_other,
    (s8 *)s_label_portable, (s8 *)s_label_treasure,
};
s8 *D_801EE494[] = {
    (s8 *)s_label_dash, (s8 *)s_label_character, (s8 *)s_label_unit,
    (s8 *)s_label_enemy_unit,
};
s8 *D_801EE4A4[] = {
    (s8 *)D_801EF890, (s8 *)s_label_sleep, (s8 *)s_label_paralyze,
    (s8 *)s_label_petrify, (s8 *)s_label_purify, (s8 *)s_label_poison,
    (s8 *)D_801EF890, (s8 *)D_801EF890,
};
static void *s_legion_formation_labels[] = {
    (void *)s_label_all, (void *)s_label_mobile_wall, (void *)s_label_right_ahead,
    (void *)s_label_left_ahead, (void *)s_label_grand_arrow, (void *)s_label_wedge_shift,
    (void *)s_label_dual_wedge, (void *)s_label_funnel_shift, (void *)s_label_wing_shift,
};
void *D_801EE4E8 = (void *)D_801EF894;
void *D_801EE4EC[] = { (void *)s_label_soldier_reserves };

extern u32 g_player_goth;
extern const u8 D_801EEE74[];
extern const u8 D_801EEEC0[];

void army_org_draw_movement_type_icon(u8 index, s32 x, s32 y);
void army_org_draw_locked_panel_overlay(s32 x, s32 y, s32 alpha);
void army_org_draw_squad_summary(u8 index, s32 x, s32 y, s32 alpha);
void army_org_draw_member_summary(s32 index, s32 x, s32 y, s32 alpha);

/* === Balance and class heading === */

/* Layers 0 and 1 read the adjacent alpha and alternate_alpha halfwords. */
static inline s16 panel_alpha(ArmyOrgWindow *window, u8 page)
{
    return ((s16 *)((u8 *)window + ARMY_ORG_OFFSETOF(ArmyOrgWindow, alpha)))[page];
}

/*
 * Draw the balance at the current window origin. The slot selects an alpha, and the field
 * holds seven digits. In army_org_update_inventory_sale_menu the unit credit is the
 * listed price shifted right by two before multiplication. The balance caps at 9,999,999
 * there.
 */
void army_org_draw_window_goth_balance(void *unused, u8 *screen, s32 slot)
{
    typedef struct { u32 value; } BalanceView;
    ArmyOrgWindow *window = (ArmyOrgWindow *)screen;
    s32 x, y;
    if (panel_alpha(window, (u8)slot) == 0) {
        return;
    }
    x = window->current[0];
    y = window->current[1];

    load_panel_numbers();
    /* The field read keeps KMC from hoisting the balance load above the panel setup. */
    army_org_draw_alternate_magnitude_digits(x + 4, y + 6, (s32)((BalanceView *)&g_player_goth)->value, 7);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x320,
                  ARMY_ORG_PANEL_ASSETS->image + 0x2828, 0x30, 0x10, 2);
    army_org_draw_panel_icon((x + 0x3A), y + 7, 0x1A);

    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x004FC3BC);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    army_org_draw_panel_icon((x + 8), y - 6, 0x1E);
    army_org_draw_panel_icon((x + 0x20), y - 6, 0x1F);
}

/*
 * Draw the class name and fixed labels for this window layer. For purchases,
 * army_org_get_class_equipment_set_price sums the prices of nonzero defaults across four
 * slots. army_org_get_class_equipment_set_purchase_limit takes the minimum of 99, whole
 * sets affordable and 99 minus the total stock of each component.
 */
void army_org_draw_selected_class_heading(s32 unused, WinG87 *window, u8 page)
{
    s16 alpha = window->alpha[page];
    s32 x;
    s32 y;
    if (alpha == 0) {
        return;
    }
    x = window->x;
    y = window->y;
    COMBAT_DRAW_PAIR(0xFA000000, alpha | 0xFFFFFF00);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xE3001201, 0);
    if (alpha == 0xFF) {
        COMBAT_DRAW_PAIR(0xE200001C, 0xF0A7008);
    } else {
        COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    }
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x300, ARMY_ORG_PANEL_ASSETS->image + 0x27E8, 0x10, 8, 4);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x4FC3BC);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    army_org_draw_4x4_tile(x + 0xB, window->h + 1, 1);
    army_org_draw_panel_icon_to_right_and_sync(x + 0x10, window->h, window->w, 0x56);
    load_class_labels(g_army_org_workspace);
    army_org_draw_panel_icon((x + 4), y - 6, 0x22);
    army_org_draw_panel_icon((x + 0x18), y + 0x14, 0x28);
    army_org_draw_panel_icon((x + 0x32), y + 0x14, 0x29);
    army_org_draw_panel_icon((x + 0x48), y + 0x14, 0x2A);
    /* The halfword at +0x5E8 indexes the class records directly, without a flag mask. */
    func_0004ef34((void *)g_class_records[*(u16 *)(g_army_org_workspace + 0x5E8)].name_ptr, x + 4, y + 4);
}

/* === Selection lookup and summary panels === */

/* Keep the statement form so KMC preserves the selected member across panel draws. */
#define LOAD_SELECTED_MEMBER(result, squad_index, slot) \
    do { (result) = ARMY_ORG_WORKSPACE->squads[(squad_index)].members[(slot)]; } while (0)

#define DRAW_PANEL_HEADING(text, left, top) \
    do { func_0004ef34((text), (left) + 4, (top) + 4); } while (0)

/* Draw the legion at (x, y) with the name of the character leading its first squad. */
static inline void draw_legion_summary(s32 x, s32 y, ArmyOrgLegion *legion, s32 character)
{
    s32 left, top;

    load_panel_numbers();
    left = x + 4;
    top = y + 4;
    army_org_draw_panel_icon(left, top, 8);
    army_org_draw_panel_icon(x + 34, top, 0);
    /* Show the low seven bits of the number. The two digit field below uses field_0B. */
    army_org_draw_signed_digits(x + 52, top, legion->number & 0x7F, 1);
    army_org_draw_panel_icon(x + 90, y + 3, 6);
    army_org_draw_alternate_magnitude_digits(x + 124, top, legion->field_0B, 2);
    army_org_draw_panel_icon(x + 6, y + 18, 5);
    /*
     * Movement uses field_0A. Formation field_07 selects both a 128 byte image and its
     * text.
     */
    army_org_draw_movement_type_icon(legion->field_0A, x + 111, y + 30);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x360, ARMY_ORG_PANEL_ASSETS->image + (legion->field_07 * 128 + 0x11C8), 16, 16, 2);

    army_org_draw_panel_icon(left, y + 28, 0x21);
    func_0004ef34(g_player_character_records[character].record.name, x + 44, y + 13);
    func_0004ef34(s_legion_formation_labels[legion->field_07], x + 22, y + 28);
}

typedef struct {
    u8 field_000[0xA4];
    u16 flags;
    u8 field_0A6[0x182 - 0xA6];
    u16 view;
    u8 field_184[0x1A0 - 0x184];
    u16 previous_legion_slot;
    u16 previous_formation_slot;
} PanelSelection;

/*
 * Resolve the window layer to a list entry, then draw its heading, member, squad or
 * legion. The cursor indexes a list of IDs. The mode chooses how far to follow a squad or
 * legion into its slots. Member zero represents the soldier pool, while 0xFF denotes an
 * empty slot.
 */
void army_org_draw_selection_summary(s32 unused, s32 window_address, u8 page)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_address;
    s16 alpha = panel_alpha(window, page);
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
    /*
     * Window 1 always uses the saved selection. Other windows require mode bit 0x02 and a
     * nonzero layer to take that path.
     */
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
    formation_slot = ((PanelSelection *)selection)->previous_formation_slot;
    legion_slot = ((PanelSelection *)selection)->previous_legion_slot;
    goto dispatch;

current_selection:
    /* The live view can differ from lists[0].page during a formation edit. */
    cursor = selection->lists[0].cursor;
    view = ((PanelSelection *)selection)->view;
    mode = selection->lists[0].mode;
    formation_slot = selection->formation_slot;
    legion_slot = selection->legion_slot;

dispatch:
    switch (view) {
    case 0:
        func_0004ef34((void *)D_801EEE74, x + 4, y + 4);
        break;
    case 1:
        DRAW_PANEL_HEADING((void *)D_801EEEC0, x, y);
        break;
    case 6: {
        ArmyOrgSelection *lookup = (ArmyOrgSelection *)g_army_org_workspace;
        /*
         * Flag 4 keeps the chosen cursor but uses the live page and slots. Pages other
         * than 3 and 4 leave the member empty.
         */
        if (((PanelSelection *)lookup)->flags & 4) {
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
        /*
         * Show reserve over total. This row fixes capacity at 1 and takes movement from
         * class pair (1, 1).
         */
        army_org_draw_signed_digits(x + 8, soldier_top, g_player_soldier_pool.reserve_count, 3);
        army_org_draw_panel_icon(x + 32, soldier_top, 7);
        army_org_draw_signed_digits(x + 42, soldier_top, g_player_soldier_pool.total_count, 3);
        army_org_draw_signed_digits(x + 178, soldier_top, 1, 1);
        army_org_draw_movement_type_icon(class_get_movement_type(1, 1), x + 237, y + 20);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
        army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x2E0, ARMY_ORG_PANEL_ASSETS->image + 0x27A8, 16, 8, 2);
        army_org_draw_panel_icon(x + 168, y + 3, 0x4D);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        break;
    case 3: {
        s32 squad_index;
        selection = (ArmyOrgSelection *)g_army_org_workspace;
        squad_index = selection->squad_indices[cursor];
        if (mode == 1) {
            /*
             * This rejects high sentinel values. The caller still has to supply a cell in
             * 0 through 8.
             */
            if (formation_slot < 0x80) {
                selection_index = ARMY_ORG_WORKSPACE->squads[squad_index].members[formation_slot];
                goto common_member;
            }
        } else {
            army_org_draw_squad_summary(squad_index, x, y, panel_alpha(window, page));
        }
        break;
    }
    case 4:
        selection = (ArmyOrgSelection *)g_army_org_workspace;
        legion = &ARMY_ORG_WORKSPACE->legions[selection->legion_indices[cursor]];
        switch (mode) {
        case 1: {
            s32 member;
            /*
             * An empty legion slot has no squad to index. Forward 0xFF to the member
             * panel.
             */
            selection_index = legion->squads[legion_slot];
            member = selection_index == ARMY_ORG_EMPTY_SLOT ? ARMY_ORG_EMPTY_SLOT :
                ARMY_ORG_WORKSPACE->squads[selection_index].members[formation_slot];
            selection_index = member;
common_member:
            army_org_draw_member_summary(selection_index, x, y, panel_alpha(window, page));
            break;
        }
        case 2:
            army_org_draw_squad_summary(legion->squads[legion_slot], x, y, panel_alpha(window, page));
            break;
        case 0:
            {
                ArmyOrgSquad *squad_record;
                /*
                 * Legion overview always uses squad slot 0. Its leader field is a cell
                 * index.
                 */
                selection_index = legion->squads[0];
                squad_record = (ArmyOrgSquad *)(g_army_org_workspace +
                    sizeof(ArmyOrgSquad) * selection_index + ARMY_ORG_OFFSETOF(ArmyOrgWorkspace, squads));
                character = squad_record->members[squad_record->leader];
            }
            if (legion->flags & 0x10) {
                army_org_draw_locked_panel_overlay(x + 56, y + 12, panel_alpha(window, page));
            }
            draw_legion_summary(x, y, legion, character);
            break;
        }
        break;
    }
}
