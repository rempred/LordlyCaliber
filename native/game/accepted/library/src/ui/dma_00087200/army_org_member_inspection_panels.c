/*
 * Army organization inspection windows. The compact panels show a member and the occupant
 * of a potential destination. The detail callbacks add equipment, row attacks, stats and
 * portraits. All coordinates are relative to the current window.
 *
 * ArmyOrgSelection supplies the member at +0x18A, squad at +0x18C and formation cell at
 * +0x19A. DetailWorkspace also exposes the alternate member at +0x1A6, equipment marker
 * at +0x1E20 and portrait index at +0x24EC.
 *
 * When tuning displayed attack counts, check both compact panels,
 * army_org_draw_row_attack_previews and army_org_calc_member_row_attack_total. They
 * calculate the leader adjustment separately. These callbacks describe the menu preview.
 */

#include "common/types.h"
#include "game/battle_clash.h"
#include "game/army_org.h"
#include "game/army_org_class_panel_draw.h"
#include "game/army_org_draw_calls.h"
#include "game/army_org_formation_rows.h"
#include "game/army_org_panel_draw.h"
#include "game/army_org_selection_list.h"
#include "game/army_org_squad_panel.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"
#include "game/combat_draw_commands.h"
#include "game/equipment_data.h"
#include "game/ovl01_sprite.h"
#include "game/scenario_panel_rect.h"

/* Use CharacterRecord56 for the player table and the scenario view for the soldier pool. */
#define g_player_character_records scenario_player_records_view
#include "game/scenario_item_views.h"
#undef g_player_character_records

typedef struct {
    u8 pad_0000[0x4];
    u8 *image;
    u8 *palette;
    u8 pad_000C[0x68 - 0xC];
    void *face_images[2];
    void *face_palettes[2];
    u8 pad_0078[0x12C - 0x78];
    u16 anim_frame;
    u8 pad_012E[0x18A - 0x12E];
    s16 selected_member;
    u8 pad_018C[0x1A6 - 0x18C];
    u16 alt_member;
    u8 pad_01A8[0x1E0C - 0x1A8];
    struct {
        u16 flag;
        u16 unk2;
        u16 unk4;
    } marker_slots[3];
    u8 pad_1E1E[2];
    u16 marker_slot;
    u8 marker_active;
    u8 pad_1E23[0x24EC - 0x1E23];
    u16 portrait_slot;
    u8 pad_24EE[2];
    SpriteTable *portraits[4];
} DetailWorkspace;

extern const u8 D_801EF890[];
extern const u8 D_801EEEEC[];
extern void *D_801EE4EC[];
static const s8 D_801EE4F0[][2] = {
    { 0, -5 }, { -2, -2 }, { -2, -2 }, { -1, -6 }, { 3, -2 }, { -4, -3 },
    { 7, -2 }, { -2, -4 }, { -3, -4 }, { -2, -4 }, { -1, -1 }, { 1, -3 },
    { -1, -4 }, { -1, -1 }, { 4, -2 }, { -5, -2 }, { 2, -4 }, { 1, -3 },
    { 3, -2 }, { 2, -2 }, { 0, -1 }, { 7, -2 }, { -3, -3 }, { -3, -4 },
    { 2, -3 }, { -1, -1 }, { 0, -3 }, { -2, -4 }, { -1, -1 }, { 4, -1 },
    { 2, -4 }, { 1, -3 }, { 0, -2 }, { -1, -2 }, { 0, -3 }, { 1, 0 },
    { 1, 0 }, { -3, -2 }, { 0, -5 }, { 0, -5 }, { 0, -5 }, { -1, -6 },
    { 0, -5 }, { 0, -1 }, { -2, -7 }, { -2, -7 }, { 1, -1 }, { 0, 0 },
    { -2, -3 }, { -2, -4 }, { 0, 0 }, { 0, -1 }, { 0, -2 }, { 3, 0 },
    { -5, -4 }, { 1, -5 }, { -7, -9 }, { -7, -9 }, { -7, -9 }, { -7, -9 },
    { -7, -10 }, { -7, -10 }, { -4, 4 }, { -4, 4 }, { -1, -2 }, { -2, 3 },
    { -3, 2 }, { -5, 2 }, { -1, 4 }, { -1, 4 }, { 1, 0 }, { 1, 0 },
    { 2, -2 }, { 2, -2 }, { -2, -8 }, { -2, -8 }, { 0, -1 }, { -1, 7 },
    { -1, 7 }, { -1, 7 }, { 0, 0 }, { 0, 0 }, { 0, 0 }, { 3, -2 },
    { 3, -2 }, { 4, -2 }, { 4, -2 }, { 0, -1 }, { 0, -3 }, { 0, 0 },
    { 0, 0 }, { 0, -2 }, { -1, -1 }, { 0, 0 }, { 3, -2 }, { -1, -6 },
    { 0, -3 }, { 2, -3 }, { 2, -2 }, { 2, -2 }, { 1, -2 }, { 1, -2 },
    { 2, -1 }, { -1, -3 }, { 0, -2 }, { 0, -2 }, { 0, -2 }, { 3, -3 },
    { 3, -3 }, { 3, -3 }, { 3, -2 }, { 3, -2 }, { 2, -2 }, { 0, 0 },
    { 0, -2 }, { 0, 0 }, { -3, -4 }, { -4, -3 }, { 3, -2 }, { -1, -4 },
    { 0, -5 }, { 2, -4 }, { 2, -3 }, { 0, -1 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 11, 17 }, { 8, -17 }, { -1, -4 }, { -4, -3 },
    { -3, -4 }, { 4, -2 }, { 1, -3 }, { -2, -4 }, { -4, -3 }, { 3, -2 },
    { -1, -1 }, { -1, -1 }, { 2, -4 }, { -2, -4 }, { -3, -3 }, { 0, -3 },
    { -3, -3 }, { 0, -1 }, { 2, -4 }, { 3, -2 }, { -2, -4 }, { 2, -3 },
    { -1, -1 }, { 0, -1 }, { 0, 0 }, { 3, -2 }, { 7, -2 }, { 3, -2 },
};

extern u16 g_player_soldier_hp_table[];
extern const u8 D_801EEEF8[];
extern const u8 D_801EEF0C[];
extern u8 D_80190F81;

extern void *D_801EE4E8;
extern s32 D_801EEF50[];
extern u8 D_06005A70[];

u16 army_org_find_squad_slot_in_legion(u16 m);
void army_org_draw_movement_type_icon(u8 k, s32 x, s32 y);
u8 func_000c1578(u16 squad, u16 slot);
void army_org_draw_category_highlight_strip(s32 x, s32 y, u8 mode, s32 alpha);
u8 attack_resolve_effective_category(u8 *, s32, s32, s32, u8, u16, u16, u16, u16);
void army_org_draw_alignment_gauge(s32 x, s32 y, u8 alignment);
u8 class_get_item_capacity(int primary_class_id, int secondary_class_id);
u16 army_org_count_soldiers_from_hp(u8 member);
s32 army_org_find_member_squad(s32 member);
void army_org_draw_attack_count(s32 x, s32 y, s32 count);
u8 class_get_leadership(int primary_class_id, int secondary_class_id);
void army_org_draw_defense_preview(s32 x, s32 y, s32 member, s32 alpha);
void army_org_draw_row_attack_previews(s32 x, s32 y, s32 character, s32 alpha);
void army_org_draw_member_equipment(s32 x, s32 y, s32 member, s32 alpha);
void army_org_draw_member_stat_totals(s32 x, s32 y, u8 table_mode, s32 character_index);
void army_org_draw_selection_summary(s32 a, s32 b, u8 c);

/* === Legion slot inspection === */

/* Read the primary or alternate alpha halfword beginning at window offset +0xE0. */
static inline s16 panel_alpha(ArmyOrgWindow *window, u8 page)
{
    return ((s16 *)((u8 *)window + ARMY_ORG_OFFSETOF(ArmyOrgWindow, alpha)))[page];
}

/*
 * Draw the selected legion slot in window layer k. Empty slots still mark the cursor in
 * the formation. Occupied slots show a squad number, movement icon and leader name.
 */
void army_org_draw_legion_slot_summary(s32 unused, s32 window_address, u8 k)
{

    s16 alpha = panel_alpha((ArmyOrgWindow *)window_address, k);
    s32 x;
    s32 y;
    s32 sq;
    if (alpha == 0) {
        return;
    }
    x = ((ArmyOrgWindow *)window_address)->current[0];
    y = ((ArmyOrgWindow *)window_address)->current[1];
    COMBAT_DRAW_PAIR(0xFA000000, alpha | 0xFFFFFF00);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xE3001201, 0);
    if (alpha == 0xFF) {
        COMBAT_DRAW_PAIR(0xE200001C, 0xF0A7008);
    } else {
        COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    }
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    {
        ArmyOrgSelection *selection = (ArmyOrgSelection *)g_army_org_workspace;
        sq = ARMY_ORG_WORKSPACE->legions[selection->legion].squads[selection->legion_slot];
    }
    load_panel_numbers();
    if (sq == 0xFF) {
        army_org_draw_empty_panel_overlay(x, y + 4, panel_alpha((ArmyOrgWindow *)window_address, k), 0);
        army_org_draw_legion_formation_marker(x + 0x6E, y + 4, ARMY_ORG_WORKSPACE->legions[((ArmyOrgSelection *)g_army_org_workspace)->legion].field_07, ((ArmyOrgSelection *)g_army_org_workspace)->legion_slot);
        return;
    }
    army_org_draw_panel_icon((x + 4), y + 4, 4);
    army_org_draw_panel_icon((x + 0x17), y + 4, 0);
    army_org_draw_signed_digits(x + 0x2C, y + 4, ARMY_ORG_WORKSPACE->squads[sq].number, 2);
    /*
     * Movement comes from the selected legion. The marker follows the squad's own legion
     * link.
     */
    army_org_draw_movement_type_icon(ARMY_ORG_WORKSPACE->legions[((ArmyOrgSelection *)g_army_org_workspace)->legion].field_0A, x + 0x5C, y + 0x20);
    if (ARMY_ORG_WORKSPACE->squads[sq].legion != 0xFF) {
        /*
         * The lookup scans nine bytes starting at squads, although the legion holds five
         * IDs.
         */
        u16 r = army_org_find_squad_slot_in_legion(sq);
        army_org_draw_legion_formation_marker(x + 0x6E, y + 4, ARMY_ORG_WORKSPACE->legions[ARMY_ORG_WORKSPACE->squads[sq].legion].field_07, r);
    }
    /* The leader is a cell index. Its member ID selects a 56 byte player record. */
    {
        u8 cell = ARMY_ORG_WORKSPACE->squads[sq].leader;
        u8 leader = ARMY_ORG_WORKSPACE->squads[sq].members[cell];
        func_0004ef34(g_player_character_records[leader].record.name, x + 4, y + 0xC);
    }
}

/* === Compact panel fields === */

/* Select the class lookup callback for one of three attack rows. */
static inline ArmyOrgRowAttackSelector row_selector(const ArmyOrgRowAttackSelector *rows, s32 row)
{
    return rows[row];
}

/* Split alignment into seven bands and clamp the upper endpoint to band 6. */
static inline void draw_alignment_mark(s32 x, s32 y, u8 alignment)
{
    u16 band = alignment / (100.0f / 7.0f);
    s32 icon;

    if (band > 6) {
        band = 6;
    }
    switch (band) {
        case 0:
        case 1:
            icon = 10;
            break;
        case 5:
        case 6:
            icon = 12;
            break;
        default:
            icon = 11;
            break;
    }
    /* The horizontal offset is 12 minus twice the band, moving left as alignment rises. */
    army_org_draw_panel_icon(x + (~(band * 2 - 12) + 1), y + 8, icon);
}

/* Draw current HP and maximum on opposite sides of the separator. */
static inline void draw_hp(s32 x, s32 y, u16 hp, u16 maximum)
{
    army_org_draw_panel_icon(x, y, 2);
    army_org_draw_signed_digits(x + 20, y, hp, -3);
    army_org_draw_panel_icon(x + 42, y, 7);
    army_org_draw_signed_digits(x + 50, y, maximum, -3);
}

/* Load the footer tile and place it beside the capacity digit. */
static inline void draw_member_footer(s32 x, s32 y)
{
    CombatDrawCommand *cmd = g_display_list_cursor;
    ArmyOrgPanelAssets *assets = ARMY_ORG_PANEL_ASSETS;

    cmd[0].first = 0xE7000000;
    cmd[0].second = 0;
    g_display_list_cursor = cmd + 1;
    cmd[1].first = 0xD7000002;
    cmd[1].second = 0x80008000;
    g_display_list_cursor = cmd + 2;
    army_org_load_4bit_panel_texture(assets->palette + 0x2E0, assets->image + 0x27A8, 16, 8, 2);
    army_org_draw_panel_icon(x, y, 0x4D);
}

/* Index the element palette in steps of 32 bytes and the image in steps of 128. */
static inline void draw_element(s32 x, s32 y, s32 element)
{
    CombatDrawCommand *cmd = g_display_list_cursor;
    ArmyOrgPanelAssets *assets = ARMY_ORG_PANEL_ASSETS;

    cmd->first = 0xDE000000;
    cmd->second = (u32)D_801EE7E8.squad;
    g_display_list_cursor = cmd + 1;
    army_org_load_4bit_panel_texture(assets->palette + ((element << 5) + 0x1E0),
                  assets->image + ((element << 7) + 0x1868), 16, 80, 2);
    army_org_draw_panel_icon(x, y, 0x54);
}

/*
 * Soldier IDs use record zero for element and equipment with class pair (1, 1). The
 * caller handles the empty sentinel separately.
 */
#define RESOLVE_MEMBER_CLASS(member_id, out_char, out_primary, out_secondary) \
    if ((member_id) >= PLAYER_CHARACTER_TABLE_COUNT) { \
        (out_char) = &g_player_character_records[0].record; \
        (out_secondary) = 1; \
        (out_primary) = 1; \
    } else { \
        (out_char) = &g_player_character_records[(member_id)].record; \
        (out_primary) = (out_char)->primary_class_id; \
        (out_secondary) = (out_char)->secondary_class_id; \
    }

/* === Formation source and destination === */

/*
 * Draw the member under inspection for this window layer. In view 1 an active selection
 * keeps its original cell for the row preview as the destination cursor moves. Other
 * views can read the squad directly or use the selected member ID.
 */
void army_org_draw_formation_member_panel(s32 unused, s32 window_address, u8 layer)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_address;
    s32 x, y;
    s32 member;
    s32 primary, secondary;
    CharacterRecord *character;
    s32 slot, row;
    void *attack_name = (void *)D_801EF890;
    s32 extra = 0;
    u8 *state;
    s32 alpha = panel_alpha(window, layer);

    if (!alpha) {
        return;
    }
    x = window->current[0];
    y = window->current[1];
    {
        CombatDrawCommand *combine;
        s32 mode;

        COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | alpha);
        COMBAT_DRAW_PAIR(0xE3000C00, 0);
        COMBAT_DRAW_PAIR(0xE3001201, 0);
        if (alpha == 255) {
            COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
        } else {
            COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
        }
        combine = g_display_list_cursor;
        combine->first = 0xFC119623;
        combine->second = 0xFF2FFFFF;
        state = g_army_org_workspace;
        slot = *(u16 *)(state + 0x19A);
        mode = *(u16 *)(state + 0x182);
        g_display_list_cursor = combine + 1;
        if (mode == 1) {
            if (!state[0x9A]) {
                /*
                 * For live slots 9 through 12 the lookup reads the four transfer bytes at
                 * +0x1A2A.
                 */
                member = func_000c1578(*(u16 *)(state + 0x18C), slot);
            } else {
                member = *(s16 *)(state + 0x18A);
                slot = *(u16 *)(state + 0x19C);
            }
            RESOLVE_MEMBER_CLASS(member, character, primary, secondary);
        } else if (!*(u16 *)(state + 0x134) || (*(u16 *)(state + 0xA4) & 0x200)) {
            /* Page zero or flag 0x200 takes the member from the formation itself. */
            u16 squad = *(u16 *)(state + 0x18C);
            if (squad >= 128) {
                member = ARMY_ORG_EMPTY_SLOT;
            } else {
                member = ((ArmyOrgWorkspace *)state)->squads[squad].members[slot];
            }
            RESOLVE_MEMBER_CLASS(member, character, primary, secondary);
        } else {
            member = *(s16 *)(state + 0x18A);
            RESOLVE_MEMBER_CLASS(member, character, primary, secondary);
        }
    }
    /*
     * Cells 0 to 2 select row 2, 3 to 5 row 1 and 6 to 8 row 0. Transfer slots skip the
     * attack draws below.
     */
    row = 2 - (slot / 3);
    if (member == ARMY_ORG_EMPTY_SLOT) {
        /* Suppress the empty overlay only when page zero and flag 0x200 coincide. */
        if (*(u16 *)(g_army_org_workspace + 0x134) || !(*(u16 *)(g_army_org_workspace + 0xA4) & 0x200)) {
            army_org_draw_empty_panel_overlay(x, y + 4, panel_alpha(window, layer), 0);
        }
        return;
    }
    /* Zero is the pool entry. There is no individual attack or HP display here. */
    if (member == 0) {
        load_panel_numbers();
        func_0004ef34(((void *const *)D_801EE4EC)[0], x + 16, y + 14);
        return;
    }
    if (member >= PLAYER_CHARACTER_TABLE_COUNT) {
        func_0004ef34((void *)D_801EEEEC, x + 40, y + 12);
    } else {
        func_0004ef34(character, x + 40, y + 12);
    }
    if (slot < 9) {
        u8 attack;
        s32 attack_primary, attack_secondary, category;
        ArmyOrgRowAttackSelector selector;

        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x340, ARMY_ORG_PANEL_ASSETS->image + 0x2B28, 32, 50, 2);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        {
            CombatDrawCommand *rectangle = g_display_list_cursor++;
            rectangle->first = 0xE4000000 | COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(x + 25)), 12, 12) |
                              COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(y + 45)), 0, 12);
            rectangle->second = COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(x + 2)), 12, 12) |
                                COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(y + 30)), 0, 12);
            COMBAT_DRAW_PAIR(0xE1000000,
                COMBAT_DRAW_FIELD(-PANEL_CLIP(x + 2, PANEL_QUARTER(x + 2), 1024), 16, 16) |
                COMBAT_DRAW_FIELD((row * 17 << 5) - PANEL_CLIP(y + 30, (y + 30) << 2, 1024), 0, 16));
        }
        {
            CombatDrawCommand *tail = g_display_list_cursor;

            attack_primary = (u8)primary;
            tail[0].first = 0xF1000000;
            tail[0].second = 0x04000400;
            tail[1].first = 0xE7000000;
            g_display_list_cursor = tail + 1;
            attack_secondary = (u8)secondary;
            tail[1].second = 0;
            selector = row_selector(data_000dbdd8.attack_for_row, row);
            g_display_list_cursor = tail + 2;
        }
        /*
         * Equipment and element can replace the row's attack ID. Read both the strip
         * category and the name from the resulting ID.
         */
        attack = selector(attack_primary, attack_secondary);
        attack_resolve_effective_category(&attack, attack_primary, attack_secondary, attack, character->element,
                    character->equipment_slot_0, character->equipment_slot_1, character->equipment_slot_2, character->equipment_slot_3);
        category = attack_get_category(attack);
        attack_name = attack_get_name(attack);
        army_org_draw_category_highlight_strip(x + 24, y + 29, category, panel_alpha(window, layer));
        army_org_panel_set_alpha(panel_alpha(window, layer));
    }
    if (member < PLAYER_CHARACTER_TABLE_COUNT) {
        army_org_draw_alignment_gauge(x + 20, y + 14, character->alignment);
    }
    load_panel_numbers();
    if (member < PLAYER_CHARACTER_TABLE_COUNT) {
        army_org_draw_panel_icon(x + 4, y + 4, 1);
        draw_hp(x + 56, y + 4, character->hp, character->max_hp);
        draw_alignment_mark(x + 20, y + 14, character->alignment);
        army_org_draw_signed_digits(x + 19, y + 4, character->level, 0);
        /* Show this class pair's contribution. Squad capacity is summed elsewhere. */
        army_org_draw_signed_digits(x + 46, y + 4, class_get_item_capacity(primary, secondary), 1);
    } else {
        /*
         * Soldiers show capacity 1 here. The HP helper subtracts the integer third of
         * maximum HP at least once, counting one even at zero HP and stopping at three.
         */
        draw_hp(x + 56, y + 4, g_player_soldier_hp_table[member], D_80190F82.pool.maximum);
        army_org_draw_signed_digits(x + 46, y + 4, 1, 1);
        army_org_draw_signed_digits(x + 8, y + 4, army_org_count_soldiers_from_hp((u8)member), 1);
        army_org_draw_panel_icon(x + 16, y + 4, 7);
        army_org_draw_signed_digits(x + 24, y + 4, 3, 1);
    }
    if (slot < 9) {
        /*
         * Resolve the assigned squad from the member. The selected squad may be the
         * destination.
         */
        if (member != ARMY_ORG_EMPTY_SLOT && (ARMY_ORG_WORKSPACE->members[member].flags & ARMY_ORG_FLAG_ASSIGNED)) {
            s32 squad_index = (u8)army_org_find_member_squad((u8)member);
            if (squad_index != ARMY_ORG_EMPTY_SLOT) {
                u8 *squad_base = g_army_org_workspace;
                ArmyOrgWorkspace *squad_view = (ArmyOrgWorkspace *)(squad_base + squad_index * (s32)sizeof(ArmyOrgSquad));
                u8 leader = squad_view->squads[0].members[squad_view->squads[0].leader];
                CharacterRecord *record = &g_player_character_records[leader].record;
                /*
                 * A different, living, nonpetrified leader with secondary class 0x21 adds
                 * one attack.
                 */
                if (record->secondary_class_id == 0x21 && leader != member && record->hp &&
                    !(record->status_flags & CHARACTER_STATUS_PETRIFIED)) {
                    extra = 1;
                }
            }
        }
        /*
         * The class lookup supplies the row count independently of the resolved attack
         * ID. Narrow the base count to a byte before adding the bonus.
         */
        army_org_draw_attack_count(x + 112, y + 34, (u8)class_get_row_attack_count(primary, secondary, (u8)row) + extra);
    }
    draw_element(x + 4, y + 12, character->element);
    draw_member_footer(x + 36, y + 3);
    if (slot < 9) {
        func_0004ef34(attack_name, x + 24, y + 30);
    }
}

#define PANEL_HALF(state, offset) (*(u16 *)((state) + (offset)))

/*
 * Draw the live destination in this layer while +0x9A is nonzero. Page zero and flag
 * 0x200 each select a short label path. The full panel evaluates the occupant at the
 * destination row, including its own assigned squad's leader bonus.
 */
void army_org_draw_formation_target_panel(s32 unused, s32 window_address, u8 layer)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_address;
    u8 alpha_layer = layer;
    s32 x, y;
    s32 member;
    s32 primary, secondary;
    CharacterRecord *character;
    s32 slot, row;
    void *attack_name = (void *)D_801EF890;
    s32 extra = 0;
    u8 attack;
    u8 *state;
    u8 *selection;
    s32 alpha = panel_alpha(window, alpha_layer);

    if (!alpha)
        return;
    x = window->current[0];
    y = window->current[1];
    army_org_panel_set_alpha(alpha);
    state = g_army_org_workspace;
    if (!state[0x9A])
        return;
    member = func_000c1578(((ArmyOrgSelection *)state)->squad, ((ArmyOrgSelection *)state)->formation_slot);
    selection = g_army_org_workspace;
    slot = ((ArmyOrgSelection *)selection)->formation_slot;
    /* In view 1, selection state 1 handles an empty destination before the label test. */
    if (selection[0x9A] == 1 && ((PANEL_HALF(selection, 0x182) == 1) & (member == ARMY_ORG_EMPTY_SLOT))) {
        army_org_draw_empty_panel_overlay(x, y + 4, panel_alpha(window, alpha_layer), 0);
        return;
    }
    selection = g_army_org_workspace;
    if (!((ArmyOrgSelection *)selection)->lists[0].page || (PANEL_HALF(selection, 0xA4) & 0x200)) {
        u16 squad = ((ArmyOrgSelection *)selection)->squad;
        if (squad >= 128)
            member = ARMY_ORG_EMPTY_SLOT;
        else
            member = ((ArmyOrgWorkspace *)selection)->squads[squad].members[((ArmyOrgSelection *)selection)->formation_slot];
        if (member != ARMY_ORG_EMPTY_SLOT) {
            /*
             * Compare the cell with the stored leader cell before choosing a soldier or
             * character label.
             */
            if (((ArmyOrgSelection *)g_army_org_workspace)->formation_slot ==
                 ARMY_ORG_WORKSPACE->squads[((ArmyOrgSelection *)g_army_org_workspace)->squad].leader) {
                func_0004ef34((void *)D_801EEEF8, x + 4, y + 8);
                func_0004ef34((void *)D_801EEF0C, x + 21, y + 28);
            } else if (member < PLAYER_CHARACTER_TABLE_COUNT) {
                func_0004ef34((void *)D_801EEEF8, x + 4, y + 16);
            } else {
                func_0004ef34(((void *const *)D_801EE4EC)[0], x + 10, y + 16);
            }
        } else {
            func_0004ef34((void *)D_801EEEF8, x + 4, y + 16);
        }
        return;
    }
    row = 2 - (u16)(((ArmyOrgSelection *)selection)->formation_slot / 3);
    if (member >= PLAYER_CHARACTER_TABLE_COUNT) {
        character = &g_player_character_records[0].record;
        secondary = 1;
        primary = 1;
    } else {
        character = &g_player_character_records[member].record;
        primary = character->primary_class_id;
        secondary = character->secondary_class_id;
    }
    if (member == ARMY_ORG_EMPTY_SLOT) {
        army_org_draw_empty_panel_overlay(x, y + 4, panel_alpha(window, alpha_layer), 0);
        return;
    }
    /* Only the nine formation cells have row selectors. Transfer cells still show HP. */
    if (slot < ARMY_ORG_SQUAD_FORMATION_SLOTS) {
        s32 attack_primary, attack_secondary, category;
        ArmyOrgRowAttackSelector selector;
        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x340, ARMY_ORG_PANEL_ASSETS->image + 0x2B28, 32, 50, 2);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        {
            CombatDrawCommand *rectangle = g_display_list_cursor++;
            rectangle->first = 0xE4000000 | COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(x + 25)), 12, 12) |
                              COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(y + 45)), 0, 12);
            rectangle->second = COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(x + 2)), 12, 12) |
                                COMBAT_DRAW_FIELD(PANEL_POSITIVE(PANEL_QUARTER(y + 30)), 0, 12);
            COMBAT_DRAW_PAIR(0xE1000000,
                COMBAT_DRAW_FIELD(-PANEL_CLIP(x + 2, PANEL_QUARTER(x + 2), 1024), 16, 16) |
                COMBAT_DRAW_FIELD((row * 17 << 5) - PANEL_CLIP(y + 30, (y + 30) << 2, 1024), 0, 16));
        }
        {
            CombatDrawCommand *tail = g_display_list_cursor;

            attack_primary = (u8)primary;
            tail[0].first = 0xF1000000;
            tail[0].second = 0x04000400;
            tail[1].first = 0xE7000000;
            g_display_list_cursor = tail + 1;
            attack_secondary = (u8)secondary;
            tail[1].second = 0;
            selector = row_selector(data_000dbdd8.attack_for_row, row);
            g_display_list_cursor = tail + 2;
        }
        /*
         * As in the source panel, the resolver can rewrite attack through its first
         * argument.
         */
        attack = selector(attack_primary, attack_secondary);
        attack_resolve_effective_category(&attack, attack_primary, attack_secondary, attack, character->element,
                    character->equipment_slot_0, character->equipment_slot_1, character->equipment_slot_2, character->equipment_slot_3);
        category = attack_get_category(attack);
        attack_name = attack_get_name(attack);
        army_org_draw_category_highlight_strip(x + 24, y + 29, category, panel_alpha(window, alpha_layer));
        army_org_panel_set_alpha(panel_alpha(window, alpha_layer));
    }
    if (member < PLAYER_CHARACTER_TABLE_COUNT)
        army_org_draw_alignment_gauge(x + 20, y + 12, character->alignment);
    load_panel_numbers();
    if (member < PLAYER_CHARACTER_TABLE_COUNT) {
        draw_hp(x + 56, y + 4, character->hp, character->max_hp);
        draw_alignment_mark(x + 20, y + 12, character->alignment);
        army_org_draw_panel_icon(x + 4, y + 4, 1);
        army_org_draw_signed_digits(x + 46, y + 4, class_get_item_capacity(primary, secondary), 1);
        army_org_draw_signed_digits(x + 19, y + 4, character->level, 0);
    } else {
        army_org_draw_signed_digits(x + 46, y + 4, 1, 1);
        draw_hp(x + 56, y + 4, g_player_soldier_hp_table[member], D_80190F82.pool.maximum);
        army_org_draw_signed_digits(x + 8, y + 4, army_org_count_soldiers_from_hp((u8)member), 1);
        army_org_draw_panel_icon(x + 16, y + 4, 7);
        army_org_draw_signed_digits(x + 24, y + 4, 3, 1);
    }
    if (slot < ARMY_ORG_SQUAD_FORMATION_SLOTS) {
        /*
         * Check the occupant's assignment and find its leader before applying the 0x21
         * test.
         */
        if (member != ARMY_ORG_EMPTY_SLOT && (ARMY_ORG_WORKSPACE->members[member].flags & ARMY_ORG_FLAG_ASSIGNED)) {
            s32 squad_index = (u8)army_org_find_member_squad(member);
            if (squad_index != ARMY_ORG_EMPTY_SLOT) {
                u8 *squad_base = g_army_org_workspace;
                ArmyOrgWorkspace *squad_view = (ArmyOrgWorkspace *)(squad_base + squad_index * sizeof(ArmyOrgSquad));
                u8 leader = squad_view->squads[0].members[squad_view->squads[0].leader];
                CharacterRecord *record = &g_player_character_records[leader].record;
                if (record->secondary_class_id == 0x21 && leader != member && record->hp &&
                    !(record->status_flags & CHARACTER_STATUS_PETRIFIED))
                    extra = 1;
            }
        }
    }
    if (slot < ARMY_ORG_SQUAD_FORMATION_SLOTS)
        army_org_draw_attack_count(x + 112, y + 34, (u8)class_get_row_attack_count(primary, secondary, (u8)row) + extra);
    draw_element(x + 4, y + 12, character->element);
    draw_member_footer(x + 36, y + 3);
    if (slot < ARMY_ORG_SQUAD_FORMATION_SLOTS)
        func_0004ef34(attack_name, x + 24, y + 30);
    if (member >= PLAYER_CHARACTER_TABLE_COUNT) {
        func_0004ef34((void *)D_801EEEEC, x + 40, y + 12);
    } else {
        func_0004ef34(character->name, x + 40, y + 12);
    }
}

/* === Member detail and equipment markers === */

#define DETAIL_WS ((DetailWorkspace *)g_army_org_workspace)

/* Use the same seven alignment bands and three icon groups as the compact panels. */
static inline void draw_detail_alignment_mark(s32 x, s32 y, u8 alignment)
{
    u16 band = alignment / (100.0f / 7.0f);
    s32 icon;

    if (band > 6) {
        band = 6;
    }
    switch (band) {
    case 0:
    case 1:
        icon = 10;
        break;
    case 5:
    case 6:
        icon = 12;
        break;
    default:
        icon = 11;
        break;
    }
    {
        s32 dx = band * 2 - 12;
        army_org_draw_panel_icon(x - dx, y + 8, icon);
    }
}

/* Skip leadership zero and use the alternate palette for leadership 2. */
static inline void draw_leadership_icon(s32 x, s32 y, s32 primary, s32 secondary)
{
    s32 badge = class_get_leadership(primary, secondary);

    if (badge) {
        ArmyOrgPanelAssets *assets;
        u8 *palette;

        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        assets = ARMY_ORG_PANEL_ASSETS;
        palette = assets->palette + 0x40;
        if (badge == 2) {
            palette = assets->palette + 0x60;
        }
        army_org_load_4bit_panel_texture(palette, assets->image + ((badge << 7) + 0x450), 16, 16, 2);
        army_org_draw_panel_icon(x, y, 13);
    }
}

/* Draw the fixed icon at the right of the member detail panel. */
static inline void draw_member_icon(s32 x, s32 y)
{
    ArmyOrgPanelAssets *assets;

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EE7E8.squad);
    assets = ARMY_ORG_PANEL_ASSETS;
    army_org_load_4bit_panel_texture(assets->palette + 0x3C0, assets->image + 0x3248, 32, 40, 2);
    army_org_draw_panel_icon(x, y, 0x12);
}

/* Keep the labels and equipment frame visible for an empty cell. */
static inline void draw_empty_detail(s32 x, s32 y, ArmyOrgWindow *window, u8 layer)
{
    s32 top = y + 4;

    army_org_draw_empty_panel_overlay(x + 104, y + 33, panel_alpha(window, layer), 0);
    draw_element(x + 14, y + 18, 0);
    draw_member_icon(x + 238, y + 22);
    load_panel_numbers();
    army_org_draw_panel_icon(x + 2, top, 0);
    army_org_draw_panel_icon(x + 88, top, 1);
    army_org_draw_panel_icon(x + 124, top, 3);
    army_org_draw_panel_icon(x + 198, top, 2);
    army_org_draw_panel_icon(x + 240, top, 7);
    draw_member_footer(x + 168, y + 3);
    army_org_draw_member_equipment(x + 2, y + 66, ARMY_ORG_EMPTY_SLOT, panel_alpha(window, layer));
}

/* Draw the selected equipment marker only once the layer is fully opaque. */
static inline void draw_detail_marker(s32 x, s32 y, u8 *window_bytes, u8 layer)
{
    DetailWorkspace *ws = DETAIL_WS;

    if ((ws->marker_slot != 0) && (panel_alpha((ArmyOrgWindow *)window_bytes, layer) == 0xFF)) {
        s32 anim_shift;
        s32 marker_x;
        s32 marker_y;

        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xED000000, 0x4FC3BC);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        /*
         * The slot is one based. Its flag selects the sign of a repeating nine frame
         * offset.
         */
        if (ws->marker_slots[ws->marker_slot - 1].flag != 0) {
            anim_shift = data_000dadd0.animation[(u16)(ws->anim_frame % 9)];
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060059E8);
        } else {
            s32 shift = data_000dadd0.animation[(u16)(ws->anim_frame % 9)];
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06005A70);
            anim_shift = -shift;
        }
        if (DETAIL_WS->marker_active != 0) {
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xFA000000, (u32)-0x5A);
            COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
        }
        {
            DetailWorkspace *cur = DETAIL_WS;
            s32 base_x = x + anim_shift;
            /*
             * Parity selects the column. Integer division by three puts slots 3 and 4 on
             * the second row.
             */
            s32 dx = ((cur->marker_slot & 1) * 0x28) - 0x94;
            s32 dy = ((u16)(cur->marker_slot / 3) * 0x1C) + 0x48;

            marker_x = base_x - dx;
            marker_y = y + dy;
        }
        army_org_draw_panel_icon(marker_x, marker_y, 0x46);
        {
            DetailWorkspace *post_ws = DETAIL_WS;
            if (post_ws->marker_active != 0) {
                s32 offset_idx;
                s32 icon_dx;
                s32 icon_dy;

                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xFA000000, (u8)panel_alpha((ArmyOrgWindow *)window_bytes, layer) | 0xFFFFFF00u);
                COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
                /* The active marker adds a second icon at a pair of offsets per slot. */
                offset_idx = (post_ws->marker_slot - 1) * 2;
                icon_dx = D_801EEF50[offset_idx];
                icon_dy = D_801EEF50[offset_idx + 1];
                army_org_load_4bit_panel_texture(post_ws->palette + data_000dadd0.palettes.panel_offset, post_ws->image + 0x8F0, 16, 16, 2);
                army_org_draw_panel_icon(marker_x + icon_dx, marker_y + icon_dy, 0x3F);
            }
        }
    }
}

/*
 * Draw the selected member's detail window, including the class, capacity and equipment
 * previews. ID 0 shows pool counts, IDs 1 through 99 use player records and soldier IDs
 * use separate HP. ID 0xFF draws just the empty detail layout.
 */
void army_org_draw_member_detail_panel(s32 unused, s32 window_address, u8 layer)
{
    u8 *window_bytes = (u8 *)window_address;
    s32 portrait_ox;
    s32 primary;
    s32 character_member;
    s32 alpha;
    s32 member;
    s32 x;
    s32 y;
    s32 secondary;
    CharacterRecord56 *character;
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_bytes;

    alpha = ((s16 *)((u8 *)window + 0xE0))[layer];
    x = window->current[0];
    y = window->current[1];
    if (alpha != 0) {
        {
            CombatDrawCommand *combine;

            COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | alpha);
            COMBAT_DRAW_PAIR(0xE3000C00, 0);
            COMBAT_DRAW_PAIR(0xE3001201, 0);
            if (alpha == 255) {
                COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
            } else {
                COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
            }
            combine = g_display_list_cursor;
            combine->first = 0xFC119623;
            combine->second = 0xFF2FFFFF;
            member = *(s16 *)(g_army_org_workspace + 0x18A);
            g_display_list_cursor = combine + 1;
        }
        if (member >= PLAYER_CHARACTER_TABLE_COUNT) {
            character = g_player_character_records;
            secondary = 1;
            primary = 1;
        } else {
            character = &g_player_character_records[member];
            primary = character->record.primary_class_id;
            secondary = character->record.secondary_class_id;
        }
        if (member == ARMY_ORG_EMPTY_SLOT) {
            draw_empty_detail(x, y, (ArmyOrgWindow *)window_bytes, layer);
            return;
        }
        /*
         * Use row zero for a soldier's defense and equipment. Keep the original member ID
         * for the attack panel's squad lookup.
         */
        character_member = member < PLAYER_CHARACTER_TABLE_COUNT ? member : 0;
        if (character_member) {
            army_org_draw_alignment_gauge(x + 32, y + 18, character->record.alignment);
            draw_leadership_icon(x + 2, y + 17, primary, secondary);
        }
        draw_element(x + 14, y + 18, character->record.element);
        if (character_member) {
            func_0004ef34(character, x + 4, y + 36);
        } else {
            func_0004ef34(D_801EE4E8, x + 4, y + 36);
        }
        {
            void *cls_name = (void *)class_get_name(primary, secondary);
            func_0004ef34(cls_name, x + 4, y + 52);
        }
        draw_member_icon(x + 238, y + 22);
        load_panel_numbers();
        if (member == 0) {
            s32 top = y + 4;
            army_org_draw_signed_digits(x + 8, top, (s32)D_80190F81, 3);
            army_org_draw_panel_icon(x + 0x20, top, 7);
            army_org_draw_signed_digits(x + 0x2A, top, (s32)g_player_soldier_pool.total_count, 3);
        }
        if (character_member) {
            s32 top;
            draw_detail_alignment_mark(x + 32, y + 18, character->record.alignment);
            top = y + 4;
            army_org_draw_panel_icon(x + 2, top, 0);
            army_org_draw_panel_icon(x + 88, top, 1);
            army_org_draw_panel_icon(x + 124, top, 3);
            draw_hp(x + 198, top, character->record.hp, character->record.max_hp);
            /* field_34, level and experience are separate values on this line. */
            army_org_draw_signed_digits(x + 19, top, character->field_34, 2);
            army_org_draw_signed_digits(x + 103, top, character->record.level, 0);
            army_org_draw_signed_digits(x + 143, top, character->experience, 0);
            army_org_draw_signed_digits(x + 178, top, class_get_item_capacity(primary, secondary), 1);
        } else {
            s32 top = y + 4;
            army_org_draw_signed_digits(x + 178, top, 1, 1);
            if (member >= PLAYER_CHARACTER_TABLE_COUNT) {
                army_org_draw_signed_digits(x + 8, top, army_org_count_soldiers_from_hp((u8)member), 1);
                army_org_draw_panel_icon(x + 19, top, 7);
                army_org_draw_signed_digits(x + 31, top, 3, 1);
                draw_hp(x + 198, top, g_player_soldier_hp_table[member], D_80190F82.pool.maximum);
            }
        }
        /*
         * 0xB2 is 178. This repeats the capacity draw at the same position even after the
         * pool or soldier path printed a literal 1.
         */
        army_org_draw_signed_digits(x + 0xB2, y + 4, class_get_item_capacity(primary, secondary) & 0xFF, 1);
        {
            u8 *window_layer = (u8 *)(((u8)layer) * 2 + (u32)window_bytes);
            /*
             * Both defense formulas scale by (secondary class physical_resistance +
             * equipment resistance adjustment at index 0 + 50) / 75. The physical formula
             * uses vitality and strength, the magic formula mentality and intelligence.
             * The panel caps both results at 999.
             */
            army_org_draw_defense_preview(x + 0xFA, y + 0x1E, character_member, *(s16 *)(window_layer + 0xE0));
            draw_member_footer(x + 168, y + 3);
            /*
             * The row preview resolves all three attacks. A power calculation requires
             * field_06[1] of 1 or 2. Category 3 uses magic, 4 and 5 use dexterity, and
             * the rest use physical power.
             */
            army_org_draw_row_attack_previews(x + 0x2A, y + 0x14, member, *(s16 *)(window_layer + 0xE0));
            if (secondary >= 0) {
                DetailWorkspace *ws;

                /*
                 * Equipment slots 1 through 4 correspond to overrides 0 through 3. An
                 * override of zero uses the class default. For a single slot preview the
                 * row attack helper uses +0x1E20 and looks up the inventory ID through
                 * the selection at +0x1BDA and the index list at +0x1BEE.
                 */
                army_org_draw_member_equipment(x + 2, y + 0x42, character_member, *(s16 *)(window_layer + 0xE0));
                ws = DETAIL_WS;
                if (ws->portraits[ws->portrait_slot] != 0) {
                    s32 clip_y = ((ArmyOrgWindow *)window_bytes)->current[1] + 0x71;
                    s32 max_y = ((ArmyOrgWindow *)window_bytes)->current[3];
                    s32 scissor_bottom;
                    s32 portrait_oy;

                    if (clip_y <= (max_y - 5)) {
                        scissor_bottom = clip_y;
                    } else {
                        scissor_bottom = max_y - 1;
                    }
                    /*
                     * Portrait offsets use the secondary class minus one. Petrification
                     * raises 0x30 by 14 pixels and 0x33 or 0x34 by 9.
                     */
                    portrait_oy = D_801EE4F0[secondary - 1][1];
                    portrait_ox = D_801EE4F0[secondary - 1][0];
                    if (((secondary == 0x30) | (secondary == 0x33)) || secondary == 0x34) {
                        if (g_player_character_records[member].record.status_flags & CHARACTER_STATUS_PETRIFIED) {
                            if (secondary == 0x30) {
                                portrait_oy -= 0xE;
                            } else {
                                portrait_oy -= 9;
                            }
                        }
                    }
                    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EE7E8.squad);
                    COMBAT_DRAW_PAIR(0xE3001201, 0x2000);
                    army_org_load_4bit_panel_texture(DETAIL_WS->palette + 0x20, DETAIL_WS->image + 0x80, 48, 48, 2);
                    army_org_draw_panel_icon(x + 0x70, y + 0x44, 0x1D);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    COMBAT_DRAW_PAIR(0xE3001001, 0);
                    COMBAT_DRAW_PAIR(0xE200001C, 0x005041C8);
                    COMBAT_DRAW_PAIR(0xE3001201, 0x2000);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    {
                        CombatDrawCommand *scissor = g_display_list_cursor++;
                        s32 left = x + 0x71;
                        s32 top;
                        s32 right;
                        s32 w0_base;
                        s32 w0;
                        s32 w1_hi;

                        /*
                         * Encode the clip rectangle in quarter pixels, mapping screen
                         * edges to 319 and 239.
                         */
                        if (left >= 0) {
                            w0_base = (((s32)((float)left * 4.0f) & 0xFFF) << 12) | 0xED000000;
                        } else {
                            w0_base = 0xED000000;
                        }
                        top = ((ArmyOrgWindow *)window_bytes)->current[1] + 0x45;
                        w0 = w0_base;
                        if (top >= 0) {
                            w0 |= (s32)((float)top * 4.0f) & 0xFFF;
                        }
                        right = x + 0x9F;
                        scissor->first = w0;
                        if (right != 0x140) {
                            w1_hi = ((s32)((float)right * 4.0f) & 0xFFF) << 12;
                        } else {
                            w1_hi = 0x4FC000;
                        }
                        scissor->second = w1_hi | (scissor_bottom == 0xF0 ? 0x3BC : ((s32)((float)scissor_bottom * 4.0f) & 0xFFF));
                    }
                    {
                        CombatDrawCommand *cmd = g_display_list_cursor;
                        DetailWorkspace *cur = DETAIL_WS;
                        s32 ox;
                        s32 oy;

                        cmd->first = 0xE7000000;
                        cmd->second = 0;
                        g_display_list_cursor = cmd + 1;
                        ox = portrait_ox + 0x88;
                        oy = portrait_oy + 0x70;
                        func_00070988(cur->portraits[cur->portrait_slot], x + ox, y + oy);
                    }
                    COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                }
            }
        }
        draw_detail_marker(x, y, window_bytes, layer);
    }
}

/* === Stat comparison and paired portraits === */

/*
 * Draw stats and portraits in the requested alpha layer. Window ID parity pairs the
 * member with its face and sprite buffers independently of the layer. The empty ID skips
 * defense and portraits but still reaches the stat and equipment frame helpers.
 */
void army_org_draw_member_stats_and_portraits(s32 unused, s32 window_address, u8 page)
{
    s32 initial_alpha;
    s32 left;
    s32 top;
    s32 member;
    s32 panel_index;
    CharacterRecord56 *character;
    s32 class_id;

    initial_alpha = ((s16 *)(((u8 *)window_address) + 0xE0))[page];
    if (initial_alpha != 0) {
        army_org_panel_set_alpha(initial_alpha);
        left = ((s32 *)((u8 *)window_address))[3];
        top = ((ArmyOrgWindow *)window_address)->current[1] + 2;
        /*
         * Halfword 119 is the window ID at +0xEE. Odd IDs use +0x1A6 and the opposite
         * buffer.
         */
        if (((u16 *)((u8 *)window_address))[119] & 1) {
            DetailWorkspace *ws = DETAIL_WS;
            member = ws->alt_member;
            panel_index = ws->portrait_slot == 0;
        } else {
            DetailWorkspace *ws = DETAIL_WS;
            panel_index = ws->portrait_slot;
            member = ws->selected_member;
        }
        if ((member != 0) & (member < PLAYER_CHARACTER_TABLE_COUNT)) {
            character = &g_player_character_records[member];
            class_id = character->record.secondary_class_id;
        } else {
            character = g_player_character_records;
            class_id = 1;
        }
        {
            CombatDrawCommand *cmd = g_display_list_cursor;
            DetailWorkspace *ws = DETAIL_WS;
            cmd->first = 0xDE000000;
            cmd->second = (u32)D_801EE7E8.squad;
            g_display_list_cursor = cmd + 1;
            army_org_load_4bit_panel_texture(ws->palette + 0x3C0, ws->image + 0x3248, 32, 40, 2);
            army_org_draw_panel_icon(left + 0xEE, top + 0x26, 0x12);
        }
        load_panel_numbers();
        /*
         * For defense, request bit 0x10 at workspace +0xA4 enables a temporary inventory
         * preview (0x20). Otherwise 0x40 requests class defaults (0x80). The helper
         * compares the recomputed values with the original pair and clears the temporary
         * bit.
         */
        if (member < ARMY_ORG_EMPTY_SLOT) {
            /* Keep this draw in its own scope for KMC's window and portrait register allocation. */
            do {
                army_org_draw_defense_preview(left + 0xFA, top + 0x2C, member, ((s16 *)(((u8 *)window_address) + 0xE0))[page]);
            } while (0);
        }
        /*
         * Table mode zero selects player records. Each displayed stat adds its equipment
         * bonus and caps at 999. Comparison colors use the class default bonus minus the
         * preview bonus.
         */
        army_org_draw_member_stat_totals(left + 0x30, top + 0x22, 0, member & 0xFF);
        army_org_draw_row_attack_previews(left + 0x2A, top + 0x24, member, ((s16 *)(((u8 *)window_address) + 0xE0))[page]);
        army_org_panel_set_alpha(((s16 *)(((u8 *)window_address) + 0xE0))[(s8)page & 0xFF]);
        /* Keep 0xFF for the empty frame. Soldier equipment comes from record zero. */
        if ((member == ARMY_ORG_EMPTY_SLOT) | (member < PLAYER_CHARACTER_TABLE_COUNT)) {
            army_org_draw_member_equipment(left + 2, top + 0x4E, member, ((s16 *)(((u8 *)window_address) + 0xE0))[page]);
        } else {
            army_org_draw_member_equipment(left + 2, top + 0x4E, 0, ((s16 *)(((u8 *)window_address) + 0xE0))[page]);
        }
        if (member != ARMY_ORG_EMPTY_SLOT) {
            if (class_id != 0) {
                DetailWorkspace *ws = DETAIL_WS;
                if (ws->face_images[panel_index] != 0) {
                    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EE7E8.squad);
                    army_org_load_8bit_panel_texture(ws->face_palettes[panel_index], ws->face_images[panel_index], 40, 48);
                    army_org_draw_panel_icon(left + 4, top + 0x20, 0x1C);
                    /*
                     * Shade the 40 by 48 face at alpha 0x80 when the corresponding HP
                     * source is zero.
                     */
                    if ((member < PLAYER_CHARACTER_TABLE_COUNT && character->record.hp == 0) ||
                        (member >= PLAYER_CHARACTER_TABLE_COUNT && g_player_soldier_hp_table[member] == 0)) {
                        s32 rect_alpha;
                        COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF6FB);
                        COMBAT_DRAW_PAIR(0xE200001C, 0x005041C8);
                        COMBAT_DRAW_PAIR(0xFA000000, 0x80);
                        COMBAT_DRAW_PAIR(0xE7000000, 0);
                        {
                            u32 lower_right_x = (((left + 0x2C) * 4) & 0xFFF) << 12;
                            u32 lower_right_y = (((top + 0x50) * 4) & 0xFFF) | 0xE4000000u;
                            COMBAT_DRAW_PAIR(
                                lower_right_x | lower_right_y,
                                ((((left + 4) * 4) & 0xFFF) << 12) | (((top + 0x20) * 4) & 0xFFF));
                        }
                        COMBAT_DRAW_PAIR(0xE1000000, 0);
                        COMBAT_DRAW_PAIR(0xF1000000, 0);
                        COMBAT_DRAW_PAIR(0xE7000000, 0);
                        rect_alpha = ((s16 *)(((u8 *)window_address) + 0xE0))[page];
                        army_org_panel_set_alpha(rect_alpha);
                    }
                    army_org_draw_panel_border(left + 4, top + 0x20, left + 0x2C, top + 0x50);
                }
                if (DETAIL_WS->portraits[panel_index] != 0) {
                    s32 portrait_oy = D_801EE4F0[class_id - 1][1];
                    s32 portrait_ox = D_801EE4F0[class_id - 1][0];
                    s32 clip_bottom;

                    /*
                     * Apply the same class specific petrification offsets as the detail
                     * window.
                     */
                    if (((class_id == 0x30) | (class_id == 0x33)) || class_id == 0x34) {
                        if (g_player_character_records[member].record.status_flags & CHARACTER_STATUS_PETRIFIED) {
                            if (class_id == 0x30) {
                                portrait_oy -= 0xE;
                            } else {
                                portrait_oy -= 9;
                            }
                        }
                    }
                    {
                        s32 clip_y = ((ArmyOrgWindow *)window_address)->current[1] + 0x81;
                        s32 max_y = ((ArmyOrgWindow *)window_address)->current[3];
                        if (clip_y <= (max_y - 5)) {
                            clip_bottom = clip_y;
                        } else {
                            clip_bottom = max_y - 1;
                        }
                    }
                    {
                        CombatDrawCommand *cmd = g_display_list_cursor;
                        DetailWorkspace *cur = DETAIL_WS;
                        cmd->first = 0xDE000000;
                        cmd->second = (u32)D_801EE7E8.squad;
                        g_display_list_cursor = cmd + 1;
                        army_org_load_4bit_panel_texture(cur->palette + 0x20, cur->image + 0x80, 48, 46, 2);
                        army_org_draw_panel_icon(left + 0x70, top + 0x52, 0x1D);
                    }
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    COMBAT_DRAW_PAIR(0xE3001001, 0);
                    COMBAT_DRAW_PAIR(0xE200001C, 0x005041C8);
                    COMBAT_DRAW_PAIR(0xE3001201, 0x2000);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                    {
                        CombatDrawCommand *scissor = g_display_list_cursor++;
                        s32 clip_left = left + 0x71;
                        s32 clip_top;
                        s32 clip_right;
                        s32 w0_base;
                        s32 w0;
                        s32 w1_hi;

                        if (clip_left >= 0) {
                            w0_base = (((s32)((float)clip_left * 4.0f) & 0xFFF) << 12) | 0xED000000;
                        } else {
                            w0_base = 0xED000000;
                        }
                        clip_top = ((ArmyOrgWindow *)window_address)->current[1] + 0x55;
                        w0 = w0_base;
                        if (clip_top >= 0) {
                            w0 |= (s32)((float)clip_top * 4.0f) & 0xFFF;
                        }
                        clip_right = left + 0x9F;
                        scissor->first = w0;
                        if (clip_right != 0x140) {
                            w1_hi = ((s32)((float)clip_right * 4.0f) & 0xFFF) << 12;
                        } else {
                            w1_hi = 0x4FC000;
                        }
                        scissor->second = w1_hi | (clip_bottom == 0xF0 ? 0x3BC : ((s32)((float)clip_bottom * 4.0f) & 0xFFF));
                    }
                    {
                        CombatDrawCommand *cmd = g_display_list_cursor;
                        DetailWorkspace *cur = DETAIL_WS;
                        s32 ox = portrait_ox + 0x88;
                        s32 oy = portrait_oy + 0x7C;
                        cmd->first = 0xE7000000;
                        cmd->second = 0;
                        g_display_list_cursor = cmd + 1;
                        func_00070988(cur->portraits[panel_index], left + ox, top + oy);
                    }
                    COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
                    COMBAT_DRAW_PAIR(0xE7000000, 0);
                }
            }
        }
    }
}

/* Draw the selection summary first, then stats and portraits in the same window layer. */
void army_org_draw_selection_with_member_stats(s32 a, s32 b, u8 c)
{
    army_org_draw_selection_summary(a, b, c);
    army_org_draw_member_stats_and_portraits(a, b, c);
}
