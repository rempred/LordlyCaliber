/*
 * Army organization class browser, equipment choices, roster totals and menu banners.
 * The list at workspace 0x1BEE holds class IDs in the browser and stock indices during
 * equipment selection. ScreenResources reads the selected class at 0x5E8. When changing
 * qualification rules, compare army_org_build_class_category_counts with
 * army_org_check_member_selection and the separate stock warnings below.
 */
#include "game/army_org.h"
#include "game/army_org_class_panel_draw.h"
#include "game/army_org_draw_calls.h"
#include "game/army_org_list_cursor.h"
#include "game/army_org_menu_panel.h"
#include "game/army_org_panel_draw.h"
#include "game/army_org_selection_list.h"
#include "game/army_org_window.h"
#include "game/battle_clash.h"
#include "game/character_equipment_preview.h"
#include "game/character_record.h"
#include "game/combat_draw_commands.h"
#include "game/equipment_data.h"
#include "game/scenario_panel_rect.h"

typedef struct {
    u8 pad0[4];
    struct Ent87 {
        s16 x;
        s16 y;
        u8 f;
        u8 pad[5];
    } e[8];
    s32 n;
    s32 id;
} Slot87;

/*
 * Main87 reads the saved entry at 0x78, menu records at 0x1AB8 and their index at
 * 0x1BD0.
 */
typedef struct {
    u8 pad0[0x30];
    u8 *p30;
    void *p34[2];
    u8 *p3C;
    void *p40[2];
    u8 pad48[8];
    u8 *p50;
    u8 *p54;
    u8 pad58[0x78 - 0x58];
    s32 cur78;
    u8 pad7C[0x1AB8 - 0x7C];
    Slot87 slot[2];
    u8 pad1B70[0x1BD0 - 0x1B70];
    s32 slotSel;
} Main87;

typedef struct {
    u8 pad00[4];
    u8 *image;
    u8 *palette;
    u8 pad0c[0x58 - 0x0C];
    u8 *image58;
    u8 pad5c[8];
    u8 *image64;
    u8 pad68[0x5E8 - 0x68];
    u16 class_index;
    u8 pad5ea[0x1BF6 - 0x5EA];
    u16 first_value;
    u8 pad1bf8[2];
    u16 second_value;
} ScreenResources;

#define SCREEN_RES ((ScreenResources *)g_army_org_workspace)

enum { EQUIPMENT_SLOTS = 4 };

/* KMC reuses getter results across calls when the table is const. */
EquipmentStatAdjustment table_000dbcd0[6] = {
    equipment_get_strength_bonus,
    equipment_get_vitality_bonus,
    equipment_get_intelligence_bonus,
    equipment_get_mentality_bonus,
    equipment_get_agility_bonus,
    equipment_get_dexterity_bonus,
};
EquipmentSelector g_army_org_default_equipment_getters[4] = {
    class_get_default_equipment_slot_0,
    class_get_default_equipment_slot_1,
    class_get_default_equipment_slot_2,
    class_get_default_equipment_slot_3,
};
EquipmentStatAdjustment D_801EF298[6] = {
    equipment_get_strength_bonus,
    equipment_get_vitality_bonus,
    equipment_get_intelligence_bonus,
    equipment_get_mentality_bonus,
    equipment_get_agility_bonus,
    equipment_get_dexterity_bonus,
};
AlternateEquipmentStatAdjustment D_801EF2B0[7] = {
    equipment_get_physical_resistance_bonus,
    equipment_get_air_resistance_bonus,
    equipment_get_fire_resistance_bonus,
    equipment_get_earth_resistance_bonus,
    equipment_get_water_resistance_bonus,
    equipment_get_virtue_resistance_bonus,
    equipment_get_bane_resistance_bonus,
};

u16 g_class_change_table[] = {
    0x0000, 0x0000, 0x8101, 0x0000, 0x8202, 0x8101, 0x8101, 0x8101,
    0x8101, 0x8101, 0x8101, 0x8101, 0x8101, 0x8202, 0x8202, 0x8202,
    0x8202, 0x8202, 0x8202, 0x8101, 0x0101, 0x0101, 0x8101, 0x8101,
    0x8101, 0x8101, 0x8101, 0x8101, 0x8202, 0x8202, 0x8202, 0x8202,
    0x8202, 0x0202, 0x8101, 0x8202, 0x0304, 0x0304, 0x0003, 0x8508,
    0x8508, 0x8508, 0x0000, 0x0001, 0x0000, 0x0404, 0x0404, 0x0404,
    0x0404, 0x0080, 0x0008, 0x0008, 0x0008, 0x0080, 0x0080, 0x0080,
    0x0610, 0x0610, 0x0610, 0x0610, 0x0610, 0x0610, 0x0610, 0x0610,
    0x0610, 0x0610, 0x0610, 0x0610, 0x0610, 0x0720, 0x0720, 0x0820,
    0x0820, 0x0020, 0x0020, 0x0920, 0x0920, 0x0000, 0x0A40, 0x0A40,
    0x0A40, 0xFFFF,
};
u8 D_801EF370[] = { 0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80 };

extern u8 D_060001A0[];
extern u8 D_06003FE8[];

extern u32 g_player_goth[];
extern signed char D_80196A58[];
extern u8 D_06005B78[];
extern u8 D_06000100[];
extern u8 D_06000120[];
extern u8 D_060000C0[];

u8 equipment_get_rank(s32 equipment);
u16 army_org_get_default_equipment_slot(s32 table, u8 member, u8 slot);
void army_org_draw_scaled_strip_row_1(s32 left, s32 top, s32 right, s32 bottom);
u8 army_org_get_legion_menu_flag(void);
s32 func_0005148c(void *text);
void *func_00040F70(u8 strategy);
u16 army_org_get_stored_character_stat(s32 table_mode, s32 member, s32 stat_index);
u16 army_org_get_stored_equipment_slot(s32 table_mode, u8 character_index, u8 slot);
s32 army_org_is_class_change_purchase_blocked(s32 equipment_id);
void bzero(void *, int);

/* === Class count panels === */
/*
 * Draw the class sprite and two counts for the given list slot.
 * army_org_build_class_category_counts counts current members in both columns. Other
 * members passing army_org_can_change_class add only to the second.
 */
static inline void draw_selected_counts(s32 x, s32 y, s32 row, s32 slot, u8 class_id)
{
    /*
     * These parallel halfword arrays use the list position, even when the row is drawn
     * alone.
     */
    army_org_draw_magnitude_digits(x + 62, (y + row * 34) + 44,
                  ((u16 *)((u32)g_army_org_workspace + ((u32)slot << 1)))[0x1C2E / 2], 2);
    army_org_draw_panel_icon(x + 78, (y + row * 34) + 44, 0x19);
    army_org_draw_magnitude_digits(x + 109, (y + row * 34) + 44,
                  ((u16 *)((u32)g_army_org_workspace + ((u32)slot << 1)))[0x1C6E / 2], 2);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    army_org_draw_class_sprite_icon(class_id, x + 4, (y + row * 34) + 30);
}

/*
 * Draw the selected class alone. func_000cc828 copies the primary cursor into the
 * secondary range at 0x1BE4 for this view.
 */
static inline void draw_class_panel(ArmyOrgWindow *window, u8 page)
{
    s32 alpha;
    s32 x, y;
    s32 slot, row;
    s32 pending;
    u8 class_id;
    PanelScrollRange *range;
    s32 current_alpha = ((s16 *)((u8 *)window + 0xE0))[page];
    x = window->current[0];
    y = window->current[1];
    if (current_alpha == 0)
        return;
    alpha = (s16)current_alpha;
    range = (PanelScrollRange *)(g_army_org_workspace + 0x1BE4);
    pending = window->pending != 0;
    army_org_panel_set_alpha(pending ? 255 : alpha);
    load_panel_numbers();
    army_org_load_8bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x5E0, ARMY_ORG_PANEL_ASSETS->image + 0x5128, 112,
                  14);
    {
        s32 visible = 0;
        u8 *state = g_army_org_workspace;
        row = 0;
        /*
         * The tab count is at 0x1DFF. Skip zero codes without leaving gaps between
         * images.
         */
        if (g_army_org_workspace[0x1DFF]) {
            do {
                u8 tab = (state + row)[0x1E00];
                if (tab) {
                    s32 left = (x + 4) + visible * 15;
                    u32 shade = state[0x9D] == row ? 255 : 96;
                    COMBAT_DRAW_PAIR(0xFA000000, (shade << 24) | (shade << 16) | (shade << 8) |
                                                     (u8)((s16 *)((u8 *)window + 0xE0))[page]);
                    PANEL_RECT(left, y + 7, left + 14, y + 21, ((state + row)[0x1E00] - 1) * 14, 0);
                    visible++;
                }
                state = g_army_org_workspace;
                row++;
            } while (row < (s32)state[0x1DFF]);
        }
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    army_org_panel_set_alpha(alpha);
    /* Fetch the low byte of the class halfword at 0x1BEE + 2 * slot. */
    slot = (s16)range->field_00;
    class_id = (g_army_org_workspace + slot * 2)[0x1BEF];
    func_0004ef34((void *)g_class_records[class_id].name_ptr, x + 42, y + 28);
    {
        CombatDrawCommand *cmd = g_display_list_cursor;
        u8 *state = g_army_org_workspace;
        cmd->first = 0xFA000000;
        cmd->second = 0xFFFFFF00 | alpha;
        g_display_list_cursor = cmd + 1;
        load_class_labels(state);
    }
    /* The selected class occupies the first display row. */
    row = 0;
    /* A pending callback lets the selected row's labels and counts use full alpha. */
    army_org_panel_set_alpha(pending && slot == (s16)range->field_00 ? 255 : alpha);
    army_org_draw_panel_icon(x + 42, (y + row * 34) + 44, 0x28);
    army_org_draw_panel_icon(x + 88, (y + row * 34) + 44, 0x2A);
    {
        CombatDrawCommand *cmd = g_display_list_cursor;
        u8 *state = g_army_org_workspace;

        cmd->first = 0xDE000000;
        cmd->second = (u32)D_060047F0;
        g_display_list_cursor = cmd + 1;
        army_org_load_4bit_panel_texture(D_06000180, (u8 *)((u32 *)state)[0x58 / 4], 80, 17, 2);
    }
    army_org_panel_set_alpha(pending && slot == (s16)range->field_00 ? 255 : alpha);
    draw_selected_counts(x, y, row, slot, class_id);
    army_org_panel_set_alpha(alpha);
    reset_class_scissor_and_load_labels();
    army_org_draw_panel_icon(x + 4, y - 4, 0x22);
    clip_class_window(window, 0);
}

/* Show the selected class and its cached counts on the requested window page. */
void army_org_draw_selected_class_counts(s32 unused, s32 address, u8 page)
{
    draw_class_panel((ArmyOrgWindow *)address, page);
}

/* Apply the window's vertical clip with a fixed right edge. */
static inline void clip_class_y(ArmyOrgWindow *window)
{
    CombatDrawCommand *p;
    u32 top, bottom;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    p = g_display_list_cursor++;
    top =
        window->current[1] >= 0 ? 0xED000000 | ((s32)(window->current[1] * 4.0f) & 0xFFF) : 0xED000000;
    p->first = top;
    bottom =
        window->current[3] != 240 ? 0x4FC000 | ((s32)(window->current[3] * 4.0f) & 0xFFF) : 0x4FC3BC;
    p->second = bottom;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* Draw counts at the scrolled row offset using the same list slot for both arrays. */
static inline void draw_class_values(s32 x, s32 y, s32 offset, s32 slot, u8 class_id)
{
    {
        u8 *state = g_army_org_workspace;
        CombatDrawCommand *cmd = g_display_list_cursor;

        cmd->first = 0xDE000000;
        cmd->second = (u32)D_060047F0;
        g_display_list_cursor = cmd + 1;
        army_org_load_4bit_panel_texture(D_06000180, (u8 *)((u32 *)state)[0x58 / 4], 80, 17, 2);
    }
    army_org_draw_magnitude_digits(x + 62, y + offset + 44,
                  ((u16 *)((u32)g_army_org_workspace + ((u32)slot << 1)))[0x1C2E / 2], 2);
    army_org_draw_panel_icon(x + 78, y + offset + 44, 0x19);
    army_org_draw_magnitude_digits(x + 109, y + offset + 44,
                  ((u16 *)((u32)g_army_org_workspace + ((u32)slot << 1)))[0x1C6E / 2], 2);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    army_org_draw_class_sprite_icon(class_id, x + 4, y + offset + 30);
}

/*
 * Draw up to three classes at 34 pixel intervals from the primary range at 0x1BDA. The
 * builder seeds unlocked classes matching the category mask and adds matching roster
 * classes absent from that list.
 */
static inline void draw_scrolling_class_panel(ArmyOrgWindow *window, u8 page)
{

    u8 class_id;
    s32 alpha;
    s32 x, y;
    s32 slot, row;
    PanelScrollRange *range;
    s32 current_alpha = ((s16 *)((u8 *)window + 0xE0))[page];
    x = window->current[0];
    y = window->current[1];
    if (current_alpha == 0)
        return;
    alpha = (s16)current_alpha;
    range = (PanelScrollRange *)(g_army_org_workspace + 0x1BDA);
    clip_class_window(window, 3);
    army_org_panel_set_alpha(alpha);
    /* The last index is inclusive in the name, label and count passes. */
    for (row = 0; row < 3; row++) {
        slot = row + range->first;
        if (slot > range->last)
            break;
        class_id = (g_army_org_workspace + 2 * slot)[0x1BEF];
        func_0004ef34((void *)g_class_records[class_id].name_ptr, x + 42, y + row * 34 + 28);
    }
    army_org_panel_set_alpha(alpha);
    load_panel_numbers();
    army_org_load_8bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x5E0, ARMY_ORG_PANEL_ASSETS->image + 0x5128, 112,
                  14);
    {
        s32 visible = 0;
        for (row = 0; row < g_army_org_workspace[0x1DFF]; row++) {
            /* Tab codes start at 1. The active shade uses the tab index at 0x9D. */
            u8 tab = (g_army_org_workspace + row)[0x1E00];
            if (tab) {
                s32 left = (x + 4) + visible * 15;
                u32 shade = g_army_org_workspace[0x9D] == row ? 255 : 96;
                COMBAT_DRAW_PAIR(0xFA000000, (shade << 24) | (shade << 16) | (shade << 8) |
                                                 (u8)((s16 *)((u8 *)window + 0xE0))[page]);
                PANEL_RECT(left, y + 7, left + 14, y + 21,
                           ((g_army_org_workspace + row)[0x1E00] - 1) * 14, 0);
                visible++;
            }
        }
    }
    {
        CombatDrawCommand *p = g_display_list_cursor;
        u8 *state = g_army_org_workspace;
        p[0].first = 0xE7000000;
        p[0].second = 0;
        g_display_list_cursor = p + 1;
        p[1].first = 0xFA000000;
        p[1].second = 0xFFFFFF00 | alpha;
        g_display_list_cursor = p + 2;
        load_class_labels(state);
    }
    for (row = 0; row < 3; row++) {
        slot = row + range->first;
        if (slot > range->last)
            break;
        army_org_draw_panel_icon(x + 42, y + row * 34 + 44, 0x28);
        army_org_draw_panel_icon(x + 88, y + row * 34 + 44, 0x2A);
    }
    /*
     * For a different class, army_org_class_change_masks_compatible requires a nonzero
     * current family and a shared mask bit for current masks 1 or 2. Mask 8 requires
     * both families to equal 5. Other current masks fail.
     */
    for (row = 0; row < 3; row++) {

        slot = row + range->first;
        if (slot > range->last)
            break;
        /*
         * Eligibility uses raw stat minima and inclusive alignment bounds. In each
         * eight byte requirement row, 0xFF skips that bound. Equipment bonuses do not
         * raise the stats used for this test.
         */
        class_id = (g_army_org_workspace + 2 * slot)[0x1BEF];
        draw_class_values(x, y, row * 34, slot, class_id);
    }
    reset_class_scissor_and_load_labels();
    army_org_draw_panel_icon(x + 4, y - 4, 0x22);
    clip_class_y(window);
    army_org_draw_list_scrollbar(window, range, 28, -12);
    /* Convert the absolute cursor to a row relative to the first visible class. */
    draw_menu_cursor(x - 8, ((s16)range->field_00 - range->first) * 34 + y + 28);
    clip_class_window(window, 0);
}

/*
 * Draw the class list and its counts. When a member is chosen, func_000cc828 also calls
 * army_org_check_member_selection with mask 0x1F7 and mode 9. That check can exclude
 * locked members, leaders and the current class even when a row contributes to a count.
 */
void army_org_draw_class_count_list(s32 unused, s32 address, u8 page)
{
    draw_scrolling_class_panel((ArmyOrgWindow *)address, page);
}

/* === Equipment choices === */
/* Load the background tile shared by occupied and empty choices. */
static inline void load_slot_background(void)
{
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EE7E8.squad);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x3E0, ARMY_ORG_PANEL_ASSETS->image + 0x34C8,
                  16, 16, 2);
}

#define PANEL_ALPHA(win, layer) ((s16 *)((u8 *)(win) + ARMY_ORG_OFFSETOF(ArmyOrgWindow, alpha)))[layer]

/* Shade a rank zero or empty row with alpha limited to 128. */
static inline void draw_rank_strip(s32 x, s32 y, ArmyOrgWindow *window, u8 page)
{
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xFA000000, PANEL_ALPHA(window, page) <= 128
                                     ? 0xFFFFFF00 | PANEL_ALPHA(window, page) : 0xFFFFFF80);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)ARMY_ORG_PANEL_ASSETS->image + 0x5B48);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000240);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0703F800);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400200, 0x240);
    COMBAT_DRAW_PAIR(0xF2000000, 0x3C03C);
    {
        u32 palette = (u32)ARMY_ORG_PANEL_ASSETS->palette + 0x8E0;
        COMBAT_DRAW_PAIR(0xFD100000, palette);
    }
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    army_org_draw_scaled_strip_row_1(x + 20, y + 10, x + 108, y + 18);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* Load the number palette for stock or comparison values. */
static inline void load_number_palette(u32 palette)
{
    COMBAT_DRAW_PAIR(0xFD100000, palette);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* Draw equipped and total counts, or just the separator for a lookup miss. */
static inline void draw_inventory_counts(u16 index, s32 y, s32 x, long row_offset)
{
    s32 top = row_offset + y;
    s32 number_x;
    top += 11;
    number_x = x + 111;
    if (index == EQUIPMENT_INVENTORY_NOT_FOUND) {
        army_org_draw_panel_icon(x + 126, top, 0x19);
    } else {
        u8 used = g_equipment_inventory[index].equipped_count;
        u8 total = g_equipment_inventory[index].total_count;
        army_org_draw_magnitude_digits(number_x, top, used, 2);
        army_org_draw_panel_icon(x + 126, top, 0x19);
        army_org_draw_magnitude_digits(x + 135, top, total, 2);
    }
}

/* Load a 256 byte tile from the equipment bank and draw it on the requested row. */
static inline void draw_inventory_icon(u16 equipment, long top, s32 left, u8 *state, s32 y)
{
    u16 tile;
    u32 offset;

    /* Keep the row addition before the tile conversion for KMC scheduling. */
    top += y;
    tile = equipment - 1;
    offset = tile * 256 + 512;
    top += 6;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD500000, ((u32 *)state)[6] + offset);
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x0707F400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5480400, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x0003C03C);
    army_org_draw_panel_icon(left, top, 0x1B);
}

/* Clip horizontally to the inventory window with the full vertical range. */
static inline void clip_inventory_x(ArmyOrgWindow *window)
{
    CombatDrawCommand *command;
    s32 left, right;
    u32 lower, upper;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    command = g_display_list_cursor++;
    left = window->current[0];
    upper = left < 0 ? 0xED000000 : (0xED000000 | (((u32)(s32)((float)left * 4.0f) & 0xFFF) << 12));
    command->first = upper;
    right = window->current[2];
    lower = right == 320 ? 0x4FC3BC : (((u32)(s32)((float)right * 4.0f) & 0xFFF) << 12) | 0x3BC;
    command->second = lower;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/*
 * Draw up to four choices for the selected equipment slot.
 * army_org_build_matching_equipment_list includes stocked entries matching the current
 * gear's category even when all copies are reserved. Confirmation in func_000d16d0
 * separately checks rank, the class lock bit and availability.
 */
static inline void draw_inventory_panel(ArmyOrgWindow *window, u8 page)
{
    s32 alpha = PANEL_ALPHA(window, page);
    s32 x = window->current[0];
    s32 y = window->current[1];
    s32 row, slot;
    u16 id;
    u8 member;
    PanelScrollRange *range;

    if (!alpha) {
        return;
    }
    range = (PanelScrollRange *)(g_army_org_workspace + PREVIEW_SELECTION_INDEX_OFFSET);
    member = g_army_org_workspace[0x18B];
    army_org_panel_set_alpha(alpha);
    /* Only members 1 through 99 supply the default for the slot numbered 1 through 4. */
    if (((member == 0) | (member >= CHARACTER_TABLE_CAPACITY)) == 0) {
        id = army_org_get_default_equipment_slot(0, member, g_army_org_workspace[0x1E21]);
    } else {
        id = 0;
    }

    /* A missing default takes the placeholder path even before the list is read. */
    if (!id) {
        load_slot_background();
        army_org_draw_panel_icon(x + 4, y + 6, 0x13);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        army_org_draw_empty_panel_overlay(x + 16, y + 16, PANEL_ALPHA(window, page), 0);
        draw_rank_strip(x, y, window, page);
        COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
        army_org_panel_set_alpha(PANEL_ALPHA(window, page));
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047F0);
        army_org_load_4bit_panel_texture(D_06000180, (void *)((u32 *)g_army_org_workspace)[22], 80, 17, 2);
        army_org_draw_panel_icon(x + 126, y + 11, 0x19);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    } else {
        equipment_get_rank(id);
        for (row = 0; row < 4; row++) {
            s32 top = row * 16 + y;
            slot = row + range->first;
            /*
             * Both passes read through the stock index map before testing the inclusive
             * last row.
             */
            id = g_equipment_inventory[
                ((u16 *)(g_army_org_workspace + PREVIEW_INVENTORY_INDICES_OFFSET))[slot]].equipment_id;
            if (slot <= range->last) {
                u8 *state;
                u32 bank;
                load_slot_background();
                army_org_draw_panel_icon(x + 4, top + 6, 0x13);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                /* Rank zero adds a strip behind the name and leaves the row visible. */
                if (equipment_get_rank(id) == 0) {
                    draw_rank_strip(x, top, window, page);
                    army_org_panel_set_alpha(PANEL_ALPHA(window, page));
                    COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
                }
                if ((s16)range->field_00 == slot && g_army_org_workspace[0x9A] == 1) {
                    army_org_draw_blue_highlight(x, top + 6, window->current[2], top + 22, PANEL_ALPHA(window, page));
                    load_highlight_palette();
                    func_0004ef34(equipment_get_name(id), x + 20, top + 7);
                    func_00050614();
                } else {
                    func_0004ef34(equipment_get_name(id), x + 20, top + 7);
                }
                COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
                state = g_army_org_workspace;
                bank = ((u32 *)state)[6];
                COMBAT_DRAW_PAIR(0xFD100000, bank);
                COMBAT_DRAW_PAIR(0xE8000000, 0);
                COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
                COMBAT_DRAW_PAIR(0xE6000000, 0);
                COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);
                draw_inventory_icon(id, row * 16, x + 4, state, y);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
            }
        }
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047F0);
        army_org_load_4bit_panel_texture(D_06000180, (void *)((u32 *)g_army_org_workspace)[22], 80, 17, 2);
        for (row = 0; row < 4; row++) {
            s32 index;
            slot = row + range->first;
            /*
             * Any nonzero mode changes the selected number palette. The name highlight
             * requires mode 1.
             */
            if ((s16)range->field_00 == slot && g_army_org_workspace[0x9A]) {
                load_number_palette((u32)D_060001A0);
            } else {
                load_number_palette((u32)D_06000180);
            }
            index = ((u16 *)(g_army_org_workspace + PREVIEW_INVENTORY_INDICES_OFFSET))[slot];
            /*
             * The cached default at 0x24FC gets icon 0x3A in place of counts.
             * Confirmation can restore that ID without a free copy by storing zero in
             * the override slot.
             */
            if (g_equipment_inventory[index].equipment_id == *(s32 *)(g_army_org_workspace + 0x24FC)) {
                if (slot <= range->last) {
                    army_org_draw_panel_icon(x + 112, y + row * 16 + 11, 0x3A);
                }
            } else if (slot <= range->last) {
                draw_inventory_counts(index, y, x, row * 16);
            }
        }
        clip_inventory_x(window);
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06003FE8);
        army_org_draw_panel_icon(x + 32, y - 3, 0x2C);
        army_org_draw_panel_icon(x + 106, y - 3, 0x2E);
        army_org_panel_reset_scissor();
        army_org_draw_list_scrollbar(window, range, 6, -12);
    }
    if (g_army_org_workspace[0x9A]) {
        army_org_panel_reset_scissor();
        draw_menu_cursor(x - 8, ((s16)range->field_00 - range->first) * 16 + y + 8);
    }
}

/* Draw the window page for the equipment cursor and its mapped inventory entries. */
void army_org_draw_equipment_choice_list(s32 unused, s32 window_address, u8 page)
{
    draw_inventory_panel((ArmyOrgWindow *)window_address, page);
}

/* === Roster totals and menu banners === */
/*
 * Show the soldier pool, member and squad totals and optionally the legion total. The
 * legion menu flag controls visibility. army_org_update_legion_creation_menu separately
 * blocks creation at six legions.
 */
void army_org_draw_army_totals(s32 unused, s32 window_address, u8 layer)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_address;
    s32 x, y, show_legions, index;

    if (PANEL_ALPHA(window, layer) == 0) {
        return;
    }
    show_legions = army_org_get_legion_menu_flag() != 0;
    x = window->current[0];
    y = window->current[1];
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047F0);
    army_org_load_4bit_panel_texture(D_06000180, (void *)((u32 *)g_army_org_workspace)[22], 80, 17, 2);
    army_org_draw_magnitude_digits(x + 32, y + 14, g_player_soldier_pool.total_count, 3);
    /*
     * army_org_unpack_workspace counts records with a primary class starting at row 0.
     * This field always subtracts one. army_org_get_roster_excess_counts uses the full
     * internal count, so 96 gives a displayed 95 and an excess of 1.
     */
    army_org_draw_magnitude_digits(x + 100, y + 14, ARMY_ORG_WORKSPACE->member_count - 1, 2);
    army_org_draw_magnitude_digits(x + 168, y + 14, ARMY_ORG_WORKSPACE->squad_count, 2);
    if (show_legions) {
        army_org_draw_magnitude_digits(x + 236, y + 14, ARMY_ORG_WORKSPACE->legion_count, 1);
    }

    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x560, ARMY_ORG_PANEL_ASSETS->image + 0x44F8, 48, 16, 2);
    army_org_draw_panel_icon(x + 12, y + 8, 0x73);
    army_org_draw_panel_icon(x + 144, y + 8, 0x74);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x580, ARMY_ORG_PANEL_ASSETS->image + 0x4678, 32, 16, 2);
    army_org_draw_panel_icon(x + 80, y + 8, 0x75);
    if (show_legions) {
        army_org_draw_panel_icon(x + 216, y + 8, 0x76);
    }
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x540, ARMY_ORG_PANEL_ASSETS->image + 0x40F8, 64, 32, 2);
    {
        CombatDrawCommand *command;
        s32 left, right;
        u32 lower, upper;
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        command = g_display_list_cursor++;
        left = window->current[0];
        upper = left < 0 ? 0xED000000 : (0xED000000 | (((u32)(s32)((float)left * 4.0f) & 0xFFF) << 12));
        command->first = upper;
        right = window->current[2];
        lower = right == 320 ? 0x4FC3BC : (((u32)(s32)((float)right * 4.0f) & 0xFFF) << 12) | 0x3BC;
        command->second = lower;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    army_org_draw_panel_icon(x + 13, y - 6, 0x6E);
    army_org_draw_panel_icon(x + 73, y - 6, 0x6F);
    army_org_draw_panel_icon(x + 156, y - 6, 0x70);
    if (show_legions) {
        army_org_draw_panel_icon(x + 219, y - 6, 0x72);
    }
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x840, ARMY_ORG_PANEL_ASSETS->image + 0x5AC8, 16, 8, 11);
    /* Add one more divider when the legion column is visible. */
    for (index = 1; (show_legions ? index < 4 : index < 3); index++) {
        s32 right = x + index * 68;
        PANEL_RECT(right - 4u, window->current[1], right, window->current[3], 0, 0);
    }
}

/*
 * Draw the current Goth balance in seven digits on layer k. After each credit
 * army_org_update_inventory_sale_menu limits the balance to 9999999.
 */
void army_org_draw_sale_goth_balance(s32 unused, s32 window_address, u8 k) {
    ArmyOrgWindow *w = (ArmyOrgWindow *)window_address;
    s16 alpha = PANEL_ALPHA(w, k);
    s32 x = w->current[0];
    s32 y = w->current[1];
    if (alpha == 0) {
        return;
    }
    COMBAT_DRAW_PAIR(0xFA000000, alpha | 0xFFFFFF00);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xE3001201, 0);
    if (alpha == 0xFF) {
        COMBAT_DRAW_PAIR(0xE200001C, 0xF0A7008);
    } else {
        COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    }
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047A0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(SCREEN_RES->image + 0x948));
    COMBAT_DRAW_PAIR(0xF5500000, 0x7000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x73FF200);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400800, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0xFC0FC);
    army_org_draw_alternate_magnitude_digits(x + 8, y + 8, (s32)g_player_goth[0], 7);
    army_org_load_4bit_panel_texture(SCREEN_RES->palette + 0x320, SCREEN_RES->image + 0x2828, 0x30, 0x10, 2);
    army_org_draw_panel_icon((x + 0x3C), y + 0xA, 0x1A);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x4FC3BC);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    army_org_draw_panel_icon((x + 8), y - 6, 0x1E);
    army_org_draw_panel_icon((x + 0x20), y - 6, 0x1F);
}

/* Align D_80196A58 at a 16 pixel inset from the right window edge. */
void army_org_draw_right_aligned_name_banner(s32 unused, s32 window_address, u8 k) {
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_address;
    s16 alpha = PANEL_ALPHA(window, k);
    s32 x = window->current[2];
    s32 y = window->current[1];
    s32 n;
    if (alpha == 0) {
        return;
    }
    COMBAT_DRAW_PAIR(0xFA000000, alpha | 0xFFFFFF00);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xE3001201, 0);
    if (alpha == 0xFF) {
        COMBAT_DRAW_PAIR(0xE200001C, 0xF0A7008);
    } else {
        COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    }
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    n = func_0005148c(D_80196A58);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x4FC3BC);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_06005B78);
    army_org_load_4bit_panel_texture(SCREEN_RES->palette + 0x520, SCREEN_RES->image + 0x3E28, 0x20, 0x2D,
                             10);
    {
        s32 w = n + 0x20;
        army_org_draw_panel_icon((x - w), y, 0x66);
    }
    {
        s32 w = n + 0x10;
        army_org_draw_panel_icon_to_right_and_sync(x - w, y + 3, x - 0x10, 0x68);
        army_org_draw_panel_icon((x - 0x10), y, 0x67);
        func_0004ef34(D_80196A58, x - w, y + 6);
    }
}

/*
 * Draw strategies 0 through 3 for the selected squad. func_000d5c54 initializes the
 * cursor from field_1E and writes the chosen position on action 1. The workspace packer
 * copies that byte into the saved squad's field_17.
 */
void army_org_draw_squad_strategy_list(s32 unused, s32 window_address, u8 layer)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_address;
    ArmyOrgSquad *squad;
    ArmyOrgListCursor *selected;
    s32 x, y, index;
    u8 squad_number;
    s32 cursor_row;
    s16 alpha;
    u8 *workspace;

    alpha = PANEL_ALPHA(window, layer);
    if (alpha == 0) {
        return;
    }
    x = window->current[0];
    y = window->current[1];
    army_org_panel_set_alpha(alpha);

    workspace = g_army_org_workspace;
    selected = (ArmyOrgListCursor *)(workspace + 0x1BDA);
    squad_number = (u8)((ArmyOrgSelection *)workspace)->squad;
    if (squad_number < 0x80) {
        squad = &((ArmyOrgWorkspace *)workspace)->squads[squad_number];
        for (index = 0; index < 4; index++) {
            s32 text_y, selected_row;
            s32 row_y = index * 16 + y;
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047A0);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            selected_row = selected->position;
            /*
             * The blue bar follows the cursor while the stored choice retains its own
             * icon.
             */
            if (selected_row == index) {
                army_org_draw_blue_highlight(x, row_y + 4, window->current[2], row_y + 20, PANEL_ALPHA(window, layer));
                func_00050604();
                {
                    CombatDrawCommand *load = g_display_list_cursor;
                    u8 *palette = D_06000080;
                    g_display_list_cursor = load + 1;
                    load[0].first = 0xFD100000;
                    load[0].second = (u32)palette;
                    g_display_list_cursor = load + 2;
                    load[1].first = 0xE8000000;
                    load[1].second = 0;
                    g_display_list_cursor = load + 3;
                    load[2].first = 0xF5000100;
                    load[2].second = 0x07000000;
                    g_display_list_cursor = load + 4;
                    load[3].first = 0xE6000000;
                    load[3].second = 0;
                    g_display_list_cursor = load + 5;
                    load[4].first = 0xF0000000;
                    load[4].second = 0x0703C000;
                    g_display_list_cursor = load + 6;
                    load[5].first = 0xE7000000;
                    load[5].second = 0;
                }
            }
            text_y = (y + 5) + index * 16;
            func_0004ef34(func_00040F70((u8)index), x + 20, text_y);
            func_00050614();
            /*
             * The marker stays on the stored strategy until the controller writes a new
             * one.
             */
            if (index == squad->field_1E) {
                COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EE7E8.squad);
                army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x440, ARMY_ORG_PANEL_ASSETS->image + 0x39C8, 64, 16, 2);
                army_org_draw_panel_icon(x + 4, text_y, 0x18);
            }
        }
    } else {
        army_org_draw_empty_panel_overlay(x + 4, y + 16, PANEL_ALPHA(window, layer), 1);
    }

    army_org_panel_reset_scissor();
    /* The cursor is drawn even after the empty squad branch. */
    cursor_row = selected->position;
    draw_menu_cursor(x - 8, (cursor_row * 16 + y) + 4);
}

/*
 * Draw the banner for the saved menu selection. Main87.slotSel picks the menu and cur78
 * picks the entry within it.
 */
void army_org_draw_selected_entry_banner(s32 unused, s32 window_address, u8 k) {
    ArmyOrgWindow *w = (ArmyOrgWindow *)window_address;
    s16 alpha = PANEL_ALPHA(w, k);
    s32 x = w->current[0];
    s32 y = w->current[1];
    Slot87 *sl;
    if (alpha == 0) {
        return;
    }
    COMBAT_DRAW_PAIR(0xFA000000, alpha | 0xFFFFFF00);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xE3001201, 0);
    if (alpha == 0xFF) {
        COMBAT_DRAW_PAIR(0xE200001C, 0xF0A7008);
    } else {
        COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    }
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    sl = &((Main87 *)g_army_org_workspace)->slot[((Main87 *)g_army_org_workspace)->slotSel];
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x4FC3BC);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    army_org_load_4bit_panel_texture(SCREEN_RES->palette + 0x5A0, SCREEN_RES->image + 0x4778, 0x20, 0x1B, 2);
    army_org_draw_panel_icon(x, y, 0x77);
    army_org_draw_panel_icon((x + 0x56), y, 0x78);
    army_org_load_4bit_panel_texture(SCREEN_RES->palette + 0x5A0, SCREEN_RES->image + 0x4928, 0x10, 0x1B, 0xC);
    army_org_draw_panel_icon((x + 0x1A), y, 0x79);
    /*
     * Entry byte f selects a 0x1A0 byte label and a 0x100 byte icon from separate
     * banks.
     */
    army_org_load_4bit_panel_texture(((Main87 *)g_army_org_workspace)->p3C, ((Main87 *)g_army_org_workspace)->p54 + sl->e[((Main87 *)g_army_org_workspace)->cur78].f * 0x1A0, 0x40, 0xD, 2);
    army_org_draw_panel_icon((x + 0x18), y + 6, 0x58);
    army_org_load_8bit_panel_texture(((Main87 *)g_army_org_workspace)->p30, ((Main87 *)g_army_org_workspace)->p50 + (sl->e[((Main87 *)g_army_org_workspace)->cur78].f << 8), 0x10, 0x10);
    army_org_draw_panel_icon((x + 5), y + 5, 0x1B);
}

/* === Class and equipment comparisons === */
/*
 * Draw the class name and counts on the layer selected by the low byte of slot. The
 * first value at 0x1BF6 counts current members. The second at 0x1BFA includes other
 * eligible members too. This view skips the stock limited count at 0x1BF8.
 */
void func_0009ed1c(void *unused, u8 *screen, s32 slot)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)screen;
    s32 alpha = PANEL_ALPHA(window, slot & 0xFF);
    s32 x;
    s32 y;
    CombatDrawCommand *command;

    if (alpha == 0) {
        return;
    }
    x = window->current[0];
    y = window->current[1];
    COMBAT_DRAW_PAIR(0xFA000000, alpha | 0xFFFFFF00);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xE3001201, 0);
    if (alpha == 0xFF) {
        COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
    } else {
        COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    }
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    func_0004ef34((void *)g_class_records[SCREEN_RES->class_index].name_ptr, x + 4, y + 4);

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047A0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(SCREEN_RES->image + 0x948));
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF200);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400800, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x000FC0FC);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047F0);
    army_org_load_4bit_panel_texture(D_06000180, SCREEN_RES->image58, 80, 17, 2);
    army_org_draw_magnitude_digits(x + 0x65, y + 7, (unsigned short)(SCREEN_RES->first_value), -2);
    army_org_draw_panel_icon(x + 0x75, y + 7, 0x19);
    army_org_draw_magnitude_digits(x + 0x7E, y + 7, (unsigned short)(SCREEN_RES->second_value), -2);
    army_org_load_4bit_panel_texture(SCREEN_RES->palette + 0x300,
                  SCREEN_RES->image + 0x27E8, 16, 8, 4);

    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x004FC3BC);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    army_org_load_4bit_panel_texture(SCREEN_RES->image64,
                  SCREEN_RES->image64 + 0x2E0, 48, 32, 2);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    command = g_display_list_cursor++;
    command->first = 0xED000000 |
        (window->current[0] < 0 ? 0 :
         COMBAT_DRAW_FIELD((s32)(window->current[0] * 4.0f), 12, 12));
    command->second = window->current[2] == 320 ? 0x004FC3BC :
        COMBAT_DRAW_FIELD((s32)(window->current[2] * 4.0f), 12, 12) | 0x3BC;
    COMBAT_DRAW_PAIR(0xE7000000, 0);

    army_org_draw_panel_icon(x + 8, y - 6, 0x22);
    army_org_draw_panel_icon(x + 0x65, y - 6, 0x28);
    army_org_draw_panel_icon(x + 0x7C, y - 6, 0x2B);
    army_org_draw_panel_icon(x + 0x60, y + 0x15, 0x47);
}

/* Return the offset for a stat row on a ten pixel pitch. */
static inline s32 stat_row_offset(s32 row, s32 pad)
{
    return row * 10 + pad;
}

/* Return whether the display value exceeds its upper bound. */
static inline s32 above(s32 value, s32 maximum)
{
    return value > maximum;
}

/*
 * Compare six stored stats plus equipment adjustments without changing the member. Rows
 * are strength, vitality, intelligence, mentality, agility and dexterity. The left
 * column uses the active preview flags. The right column recomputes bonuses slot by
 * slot with one proposed replacement.
 */
void army_org_draw_equipment_stat_comparison(s32 unused, s32 window_address, u8 page)
{
    ArmyOrgWindow *window = (ArmyOrgWindow *)window_address;
    s16 alpha = ((ArmyOrgWindow *)((u8 *)window + page * 2))->alpha;
    s32 x;
    s32 y;
    s32 row;
    s16 selected;
    u8 member;
    u16 preview_item;
    PanelScrollRange *range;

    if (!alpha) {
        return;
    }

    selected = (s16)((ArmyOrgSelection *)g_army_org_workspace)->member;
    x = window->current[0];
    y = window->current[1];
    /* The stat reads use row zero for selections of 100 or more. */
    member = selected < 100 ? selected : 0;
    range = (PanelScrollRange *)(g_army_org_workspace + PREVIEW_SELECTION_INDEX_OFFSET);

    army_org_panel_set_alpha(alpha);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047A0);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x3A0, ARMY_ORG_PANEL_ASSETS->image + 0x2F48, 32,
                  48, 2);
    for (row = 0; row < 6; row++) {
        s32 dy = row * 10 + 6;
        PANEL_RECT(x + 2, y + dy, x + 24, y + dy + 8, 0, row * 8);
    }

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047A0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(ARMY_ORG_PANEL_ASSETS->image + 0x948));
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF200);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400800, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0xFC0FC);

    {
        /*
         * This lookup uses the original member and slot low bytes. Only a slot with
         * effective gear takes a candidate from the list.
         */
        u16 has_equip = army_org_get_character_equipment(0, g_army_org_workspace[0x18B],
                                                         g_army_org_workspace[0x1E21]);
        preview_item = 0;
        if (has_equip) {
            /*
             * Resolve the signed cursor through the halfword stock map to get the
             * candidate ID.
             */
            u16 index = ((u16 *)(g_army_org_workspace +
                                 PREVIEW_INVENTORY_INDICES_OFFSET))[(s16)range->field_00];
            preview_item = g_equipment_inventory[index].equipment_id;
        }
    }

    for (row = 0; row < 6; row++) {
        s32 slot;
        /*
         * Start the proposed total at the raw stat. Keep the full current sum for
         * comparisons.
         */
        s32 result = army_org_get_stored_character_stat(0, member, (u8)row);
        s32 current = result + army_org_sum_preview_stat_bonus(0, member, (u8)row);

        {
            s32 disp = current;
            if (above(disp, 999)) {
                disp = 999;
            }
            army_org_draw_signed_digits(x + 25, y + stat_row_offset(row, 7), disp, -3);
        }

        for (slot = 1; slot < 5; slot++) {
            /* For the chosen slot a zero candidate contributes nothing. */
            if (slot == *(u16 *)(g_army_org_workspace + PREVIEW_EQUIPMENT_SLOT_OFFSET)) {
                if (preview_item) {
                    result += (table_000dbcd0[row])(preview_item);
                }
            } else {
                /*
                 * Other slots call the adjustment even for ID zero, after applying any
                 * class default.
                 */
                result += (table_000dbcd0[row])(
                    army_org_get_character_equipment(0, member, (u8)slot));
            }
        }

        /*
         * Compare before the upper cap. For example, 1001 to 1004 shows 999 twice with
         * an increase arrow. Neither display path imposes a lower bound.
         */
        if (current < result) {
            load_number_palette((u32)D_06000100);
        } else if (result < current) {
            load_number_palette((u32)D_06000120);
        } else {
            load_number_palette((u32)D_060000C0);
        }

        {
            s32 disp = result;
            if (above(disp, 999)) {
                disp = 999;
            }
            army_org_draw_signed_digits(x + 54, y + stat_row_offset(row, 7), disp, -3);
        }

        load_number_palette((u32)D_060000C0);
        army_org_draw_panel_icon(x + 46, y + stat_row_offset(row, 7), 0x44);

        /* Equal totals omit both direction icons. */
        if (current < result) {
            army_org_draw_panel_icon(x + 75, y + stat_row_offset(row, 6), 0x42);
            army_org_draw_panel_icon(x + 84, y + stat_row_offset(row, 7), 0x40);
        } else if (result < current) {
            army_org_draw_panel_icon(x + 75, y + stat_row_offset(row, 7), 0x43);
            army_org_draw_panel_icon(x + 84, y + stat_row_offset(row, 7), 0x41);
        }
    }
}

/* Return whether a positive number of halfwords fits before a nonnull end pointer. */
static inline s32 equipment_range_present(const u16 *begin, const u16 *end, s32 count)
{
    return end && count > 0 && end - begin >= count;
}

/* Load the tile for a nonzero equipment ID from the bank at 0x18. */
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

/* Place one default equipment icon in the two column grid. */
static inline void draw_class_slot(s32 left, s32 top, u32 equipment_id)
{
    load_equipment_tile(equipment_id);
    army_org_draw_panel_icon(left, top, 0x1B);
}

/* === Class equipment requirements === */
/*
 * Draw the four target slots and blink a warning for each missing default. As in
 * army_org_calc_class_change_equipment_cost, a free copy or a match in any raw or
 * effective slot suffices. Repeated requirements do not consume a copy during this
 * scan.
 */
void army_org_draw_class_equipment_availability(s32 unused, s32 window_address, u8 layer)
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
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EE7E8.squad);
    army_org_load_4bit_panel_texture(ARMY_ORG_PANEL_ASSETS->palette + 0x3E0, ARMY_ORG_PANEL_ASSETS->image + 0x34C8, 16, 16, 2);
    slot_index = 0;
    do {
        army_org_draw_panel_icon((x + 6) + ((slot_index & 1) * 0x16),
                      (y + 0x0A) + ((slot_index / 2) * 0x16),
                      0x13);
        slot_index++;
    } while (slot_index < EQUIPMENT_SLOTS);

    state = g_army_org_workspace;
    /* A disabled preview leaves all four backgrounds visible. */
    if (state[0x60C] == 0) {
        return;
    }

    {
        u8 selected_member = (u8)((ArmyOrgSelection *)state)->member;
        bzero(equipment, EQUIPMENT_SLOTS * sizeof(*equipment));
        member = selected_member;
        if (equipment_range_present(equipment + EQUIPMENT_SLOTS, equipment + 2 * EQUIPMENT_SLOTS, EQUIPMENT_SLOTS)) {
            u8 member_index = member;
            slot_index = 0;
            do {
                s32 next = slot_index + 1;
                u8 slot = next;
                u16 stored;
                u16 item;
                /*
                 * Slots 0 through 3 hold stored overrides. Slots 4 through 7 hold the
                 * effective IDs with duplicates of the corresponding override cleared.
                 */
                stored = army_org_get_stored_equipment_slot(0, member_index, slot);
                equipment[slot_index] = stored;
                item = army_org_get_character_equipment(0, member_index, slot);
                equipment[slot_index + EQUIPMENT_SLOTS] = item;
                /*
                 * An override can hide a class default from this scan. The gear check
                 * in army_org_can_change_class also considers defaults underneath
                 * overrides.
                 */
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

        /* Class 0xFF skips both the target icons and the availability scan. */
        if (menu[0x5E9] == 0xFF) {
            return;
        }

        {
            u8 selection = menu[0x5E9];

            for (slot_index = 0; slot_index < EQUIPMENT_SLOTS; slot_index++) {
                /*
                 * Both class arguments name the target. Zero leaves this grid cell
                 * empty.
                 */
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

            /*
             * Skip stock reads for the 0x1FF miss sentinel. A fully reserved stack
             * contributes no free copy.
             */
            if (inventory_index != EQUIPMENT_INVENTORY_NOT_FOUND) {
                available = g_equipment_inventory[inventory_index].equipped_count
                         < g_equipment_inventory[inventory_index].total_count;
            }

            /* A match in any slot suffices even if the stock lookup failed. */
            for (scan = 0; scan < 2 * EQUIPMENT_SLOTS; scan++) {
                if (*slot == equipment[scan]) {
                    available++;
                    break;
                }
            }

            /*
             * Counter bit 0x10 controls blinking. A nonzero purchase block byte selects
             * icon 0x65, otherwise the panel uses 0x5A. These marks alone do not check
             * funds.
             */
            if ((u8)available == 0
                    && (*(u16 *)(g_army_org_workspace + 0x12C) & 0x10)) {
                if (army_org_is_class_change_purchase_blocked(*slot) & 0xFF) {
                    u8 *icon = SCREEN_RES->image64;
                    army_org_load_4bit_panel_texture(icon + 0x240,
                                  icon + 0xB8D8,
                                  0x10, 9, 2);
                    army_org_draw_panel_icon((x + 5) + ((slot_index & 1) * 0x16),
                                  (y + 0x12) + ((slot_index / 2) * 0x16),
                                  0x65);
                } else {
                    u8 *icon = SCREEN_RES->image64;
                    army_org_load_4bit_panel_texture(icon + 0x220,
                                  icon + 0xB868,
                                  0x20, 7, 2);
                    army_org_draw_panel_icon((x + 4) + ((slot_index & 1) * 0x16),
                                  (y + 0x14) + ((slot_index / 2) * 0x16),
                                  0x5A);
                }
            }
        }
    }
}
