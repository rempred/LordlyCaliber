/*
 * Legion order editor. D_801969BA starts at the five squad IDs in each 11 byte legion
 * record. D_80219670 mirrors those IDs for selection. A vacant legion slot holds 0xFF.
 * Slot 0 is fixed above two columns, slots 1 and 3 in one, 2 and 4 in the other.
 *
 * D_8021965D is the cursor and D_80219664 holds the first selection or -1. When
 * changing legal moves, check scenario_update_legion_slot_order, the colors in
 * func_001A7700 and the arrows in scenario_draw_legion_slot_panel. Only the update path
 * authorizes a swap.
 */

#include "common/bcopy.h"
#include "game/class_sprite_table.h"
#include "common/types.h"
#include "game/boot_command_stream.h"
#include "game/dialog134.h"
#include "game/map_unit.h"
#include "game/ovl09_draw.h"
#include "game/panel_constructor.h"
#include "game/panel_rect_call.h"
#include "game/scenario_item_views.h"
#include "game/scenario_loader_1a4c10.h"
#include "game/scenario_loader_draw.h"
#include "game/unit_record_lookup.h"

typedef struct {
    s32 x, y;
} SlotPosition;

extern Panel *D_80219678[2];
extern Panel *D_8021967C;
void *D_80219680;
extern s32 D_801F3658;
s32 D_8021964C;
s32 D_80219684;
s32 D_80219630;
s32 D_80219664;
s32 D_80219660;
s32 D_80219644;
s32 D_8021966C;
extern s32 D_801F0B94;
extern s32 D_801ED5B0;
extern s32 D_801F0B98;
extern s32 D_801F3618;
extern u8 D_801969BA[][11];
u8 D_80219670[5];
u8 D_8021965D;
u8 D_8021965C;
u8 D_80219648;
u8 D_80219668;
extern u8 D_80210219;
static u8 D_80219610;
static u8 *D_80219614;
static u8 D_80219618;
static u8 D_80219619[5];
extern struct SquadScreenState *D_801ED5C0;
#include "game/stage_map_tile_setup.h"
u8 D_80219550 = 0;
u16 D_80219554[6] = { 0x100, 0x200, 0x600, 0, 0, 0 };
static SlotPosition D_80219560[5] = {
    { 0, 0 }, { 4, 30 }, { 42, 18 }, { 31, 57 }, { 69, 45 },
};
extern u8 D_80187C59[][72];
extern u8 D_80213648[];
extern u8 D_801F3A10[];
extern u8 D_801F39B0[];
extern const u16 D_80212768[];
extern const u16 D_80212518[];
extern const u8 D_80212410[];
extern s32 D_801F0DE0;
extern u8 D_801F0FDF;
extern u8 D_801F0FE0;
extern u8 D_801F0FE1;
extern u16 *D_800C4BDC;
extern u16 *D_800C4C4C;
extern u16 *D_801F0CA0;

void func_00052284(struct Panel *);
void func_0015DF10(u32 value);
void *func_00040F70(u8 strategy);
void stage_map_load_palette_256(u32 palette);
s32 class_get_icon_index(s32 primary, s32 secondary);
s32 map_unit_get_command_menu_mode(void *u);

static void func_001A61FC(void);
static void func_001A6270(void);
static void func_001A7700(void);

/* === Editor setup and selection === */

/*
 * Start on slot 0 of the selected map unit's legion. The lookup result goes straight
 * into the row subscript, so the command needs a unit with a legion. Clear both
 * selections and start the fade with the first squad on display.
 */
void func_001A59F0(void)
{
    /* Preserve the four unused words in the retail stack frame. */
    s32 frame_space[4];
    s32 slot;
    D_8021964C = func_0012E968(g_map_unit_ptrs[D_801F3658]);
    bzero(D_80219670, 5);
    slot = 0;
    while (1) {
        D_80219670[slot] = D_801969BA[D_8021964C][slot];
        if (++slot < 5)
            continue;
        D_8021965D = 0;
        break;
    }
    /*
     * Selection indices use -1 while idle. A squad byte of 0xFF is a real vacancy in
     * the working row.
     */
    D_80219684 = -1;
    D_80219630 = -1;
    D_80219664 = -1;
    D_80219660 = -1;
    D_80219644 = -1;
    D_80219678[0] = 0;
    D_8021967C = 0;
    D_80219680 = 0;
    D_8021966C = 0;
    D_8021965C = 1;
    D_80219648 = 0;
    D_80219668 = 0;
    D_80219618 = 0;
    D_801F3618 = D_801969BA[D_8021964C][0];
    D_801ED5B0 = -1;
    D_801F0B94 = 178;
    D_801F0B98 = 122;
    D_80219614 = boot_command_stream_dispatch(0x0218E9B4, 4, -3, 2);
    D_80210219 = 0x22;
}

/* Close the existing panels, clear the pending request and restore display mode 0x11. */
void scenario_close_legion_slot_panels(void)
{
    s32 pad[4];
    if (D_80219678[0] != ((void *)0)) {
        func_00052284(D_80219678[0]);
    }
    if (D_80219630 != -1) {
        func_00052284(D_8021967C);
    }
    D_8021966C = 0;
    D_80210219 = 0x11;
}

/*
 * Advance the fade and panels, then consume a request from
 * scenario_handle_legion_slot_input. A positive request selects a source or attempts a
 * move. Cancel drops a retained source first and closes the editor when none is
 * selected.
 */
void scenario_update_legion_slot_order(void)
{
    /* Preserve the four unused words in the retail stack frame. */
    s32 frame_space[4];
    if (!D_8021965C || !D_801ED5C0)
        return;
    switch (D_8021965C) {
    /*
     * Fade in by 10 to 255, hold in state 2, then fade out by 24. The last step
     * releases the image and sends -100 back to the input handler.
     */
    case 1:
        if (D_80219648 + 10 >= 256) {
            D_80219648 = 255;
            D_8021965C = 2;
        } else
            D_80219648 += 10;
        break;
    case 2:
        break;
    case 3:
        if (D_80219648 - 24 < 0) {
            D_80219648 = 0;
            D_8021965C = 0;
            D_8021966C = -100;
            boot_command_stream_resource_node_dispatch(0x0218E9B4, 4, -20, 2);
        } else
            D_80219648 -= 24;
        return;
    }
    D_8021964C = func_0012E968(g_map_unit_ptrs[D_801F3658]);
    /*
     * The left panel follows the cursor until a source is retained. The right panel
     * then tracks the prospective destination.
     */
    if (D_80219664 == -1)
        D_80219644 = D_80219670[D_8021965D];
    func_001A61FC();
    if (D_80219664 != -1) {
        D_80219660 = D_80219670[D_8021965D];
        func_001A6270();
    } else if (D_80219630 != -1) {
        func_00052284(D_8021967C);
        D_80219630 = -1;
    }
    if (D_8021966C == 0)
        return;
    /* Keep the request pending while the message dialog returns 2. */
    if (D_80219668) {
        if (stage_map_update_message_dialog(D_80219610, 0, 0, 0, 1, 120) != 2) {
            D_80219668 = 0;
            D_8021966C = 0;
        }
    } else if (D_8021966C > 0) {
        /* Slot 0 is locked in either selection phase. */
        if (D_8021965D == 0) {
            D_80219610 = 0x3F;
            D_80219668 = 1;
            func_0015DF10(9);
        } else if (D_80219664 == -1) {
            /*
             * A vacancy cannot start a move. Slots 3 and 4 also require an occupied
             * slot two places earlier in the same column.
             */
            if (D_80219670[D_8021965D] == 0xFF) {
                D_8021966C = 0;
                func_0015DF10(9);
            } else if (D_8021965D >= 3) {
                if (D_80219670[D_8021965D - 2] != 0xFF) {
                    D_80219664 = D_8021965D;
                    D_8021966C = 0;
                    func_001A7700();
                    func_0015DF10(6);
                } else {
                    D_80219610 = 0x40;
                    D_80219668 = 1;
                    func_0015DF10(9);
                }
            } else {
                D_80219664 = D_8021965D;
                D_8021966C = 0;
                func_001A7700();
                func_0015DF10(6);
            }
        } else if (D_80219644 == D_80219670[D_8021965D]) {
            /* Compare squad IDs here. Selecting the same ID again gives message 0x42. */
            D_80219610 = 0x42;
            D_80219668 = 1;
            func_0015DF10(9);
        } else if (D_80219670[D_8021965D] != 0xFF) {
            /*
             * Different occupied squads can trade places even within a column. No
             * vacancy will remain behind.
             */
            if (D_80219644 != 0xFF) {
                scenario_swap_legion_squad_slots();
                D_80219664 = -1;
                goto finish_swap;
            } else if (D_80219664 % 2 == D_8021965D % 2) {
                /*
                 * This branch handles an empty retained source. The ordinary first
                 * selection above excludes that case.
                 */
                D_80219610 = 0x41;
                D_80219668 = 1;
                func_0015DF10(9);
            } else if (D_8021965D < 3 && D_80219670[D_8021965D + 2] != 0xFF) {
                D_80219610 = 0x41;
                D_80219668 = 1;
                func_0015DF10(9);
            } else {
                goto swap_slots;
            }
        } else {
            /*
             * Moving into a vacancy must cross columns. Slots 1 and 3 are odd, 2 and 4
             * are even.
             */
            if (D_80219664 % 2 == D_8021965D % 2) {
                D_80219610 = 0x41;
                D_80219668 = 1;
                func_0015DF10(9);
            } else if (D_8021965D >= 3 && D_80219670[D_8021965D - 2] == 0xFF) {
                /* A lower destination needs its upper squad in place. */
                D_80219610 = 0x40;
                D_80219668 = 1;
                func_0015DF10(9);
            } else if (D_80219664 < 3 && D_80219670[D_80219664 + 2] != 0xFF) {
                /* An upper source cannot leave a lower squad on its own. */
                D_80219610 = 0x41;
                D_80219668 = 1;
                func_0015DF10(9);
            } else {
            swap_slots:
                scenario_swap_legion_squad_slots();
                D_80219664 = -1;
            finish_swap:
                func_0015DF10(0);
                D_8021966C = 0;
            }
        }
    } else {
        if (D_80219664 != -1) {
            /*
             * Undo only the pending choice. Completed swaps already changed the legion
             * row.
             */
            D_8021965D = D_80219664;
            D_80219664 = -1;
            D_8021966C = 0;
        } else {
            if (D_80219678[0])
                func_00052284(D_80219678[0]);
            if (D_80219630 != -1)
                func_00052284(D_8021967C);
            D_80210219 = 0x11;
            D_8021966C = 0;
            D_801F3618 = -1;
            D_8021965C = 3;
            D_80219648 -= 24;
        }
        func_0015DF10(1);
    }
}

/*
 * Exchange the retained and highlighted squad bytes in the legion, then refresh both
 * working slots. Formation and individual member positions stay unchanged.
 */
void scenario_swap_legion_squad_slots(void)
{
    s32 first = D_80219664;
    s32 second = D_8021965D;
    u8 *row = D_801969BA[D_8021964C];
    u8 saved = row[first];
    row[first] = row[second];
    D_801969BA[D_8021964C][second] = saved;
    D_80219670[first] = D_801969BA[D_8021964C][first];
    D_80219670[second] = D_801969BA[D_8021964C][second];
}

/* === Squad panels and slot display === */

/* Create the left panel once for the highlighted or retained squad. */
static void func_001A61FC(void)
{
    Panel **p = &D_80219678[0];
    if (*p == ((void *)0)) {
        *p = func_00051eb0(0, 0, scenario_draw_legion_slot_panel, 0x18, 0x18, 0x1C, 0x1C, 0x18, 0x18, 0x91, 0x4A);
    }
}

/* Open the right panel on the second selection, using -1 as the closed state. */
static void func_001A6270(void)
{
    if (D_80219630 == -1) {
        D_80219630 = D_80219660;
        D_80219678[1] = func_00051eb0(0, 0, scenario_draw_legion_slot_panel, 0x124, 0x18, 0x128, 0x1C, 0xAF, 0x18, 0x128, 0x4A);
    }
}

/*
 * Draw the squad selected by panel identity at the requested page alpha. The right
 * panel also previews a swap with two arrows or a vacancy move with one.
 */
void scenario_draw_legion_slot_panel(Panel *panel, s32 page)
{
    s32 x, y, squad, slot;
    u8 slots[5];
    s32 pos, col, row;
    if (PANEL_ALPHA(panel, page) == 0)
        return;
    x = panel->field2C;
    y = panel->field30;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, page));
    squad = panel == D_80219678[0] ? D_80219644 : D_80219660;
    stage_map_load_digit_sheet();
    if (squad != 0xFF) {
        stage_map_draw_icon(x + 4, y + 4, 4);
        stage_map_draw_icon(x + 23, y + 4, 0);
        stage_map_draw_signed_digits(x + 40, y + 4, g_squad_records[squad].number, 2);
        stage_map_draw_movement_type(g_legion_records[D_8021964C].move_type - 1, x + 88, y + 4);
        stage_map_draw_icon_24(x + 6, y + 32);
        if (g_legion_records[D_8021964C].squads[0] == squad) {
            D_8018F480 = 1;
            COMBAT_DRAW_PAIR(0xE3001001, 0);
            COMBAT_DRAW_PAIR(0xFD100000, (u32)D_801F0BCC);
            COMBAT_DRAW_PAIR(0xF5100000, 0x07080200);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x070D7156);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5100C00, 0x80200);
            COMBAT_DRAW_PAIR(0xF2000000, 0x5C020);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR((0xE4000000 | COMBAT_DRAW_FIELD((x + 19) * 4, 12, 12)) |
                                 COMBAT_DRAW_FIELD((y + 28) * 4, 0, 12),
                             XY_WORD((x + 9) * 4, (y + 19) * 4));
            COMBAT_DRAW_PAIR(0xE1000000, 0x01000000);
            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
            D_8018F480 = 2;
        }
        stage_map_load_icon_texture(D_801F36C0 + 0x360, D_801F0B90 + ((g_legion_records[D_8021964C].formation << 7) + 0x11C8), 16, 16,
                      2);
        stage_map_draw_icon(x + 68, y + 2, 0x21);
        stage_map_load_icon_texture(D_801F36C0 + 0x1A0, D_801F0B90 + 0x1648, 16, 4, 2);
        /* Find the squad in formation order before looking up its marker position. */
        func_0012AE10(slots, (u8 *)&g_legion_records[D_8021964C], g_legion_records[D_8021964C].formation);
        for (slot = 0; slot < 5; slot++)
            if (slots[slot] == squad)
                break;
        /*
         * The high nibble supplies the column in steps of three pixels. The low nibble
         * supplies the row offset.
         */
        pos = D_8021021C[g_legion_records[D_8021964C].formation - 1][slot];
        col = (pos >> 4) * 3 + 68;
        row = (pos & 15) + 2;
        stage_map_draw_icon(x + col, y + row, 0x36);
        func_0004ef34(func_00040F70(g_squad_records[squad].field_17), x + 28, y + 32);
        func_0004ef34(g_player_character_records[g_squad_records[squad].members[0]].name, x + 28, y + 16);
    } else {
        DRAW_EMPTY_PANEL(panel, page, x, y);
    }
    g_display_list_cursor->first = 0xDE000000;
    g_display_list_cursor->second = (u32)&D_801EB1D0;
    g_display_list_cursor++;
    /*
     * Only the second panel draws arrows. Repeat the occupancy and column checks here
     * so the preview follows the move rules.
     */
    if (panel == D_80219678[1] && D_80219664 != -1 && D_8021965D != 0) {
        if (D_80219670[D_8021965D] != 0xFF) {
            if (D_80219644 != 0xFF) {
                if (D_80219644 != D_80219670[D_8021965D]) {
                    stage_map_set_scissor(PANEL_RECT(panel, 0) - 32, PANEL_RECT(panel, 1), PANEL_RECT(panel, 2),
                                  PANEL_RECT(panel, 3));
                    stage_map_draw_icon(x - 21, y + 25, 0x24);
                    stage_map_draw_icon(x - 21, y + 7, 0x25);
                }
            } else {
                if (D_80219664 % 2 != D_8021965D % 2 &&
                    (D_8021965D >= 3 || D_80219670[D_8021965D + 2] == 0xFF)) {
                    stage_map_set_scissor(PANEL_RECT(panel, 0) - 32, PANEL_RECT(panel, 1), PANEL_RECT(panel, 2),
                                  PANEL_RECT(panel, 3));
                    stage_map_draw_icon(x - 21, y + 16, 0x24);
                }
            }
        } else if (D_80219644 != 0xFF && D_80219664 % 2 != D_8021965D % 2 &&
                   (D_8021965D < 3 || D_80219670[D_8021965D - 2] != 0xFF) &&
                   (D_80219664 >= 3 || D_80219670[D_80219664 + 2] == 0xFF)) {
            stage_map_set_scissor(PANEL_RECT(panel, 0) - 32, PANEL_RECT(panel, 1), PANEL_RECT(panel, 2),
                          PANEL_RECT(panel, 3));
            stage_map_draw_icon(x - 21, y + 16, 0x25);
        }
    }
}

/* Load one tile and set its render extent in the display list. */
#define LOAD_TILE(image, load_tile, tile_flags, block, render_tile, extent)                                  \
    {                                                                                                        \
        COMBAT_DRAW_PAIR(0xFD500000, (u32)(image));                                                          \
        COMBAT_DRAW_PAIR(0xF5500000, (load_tile));                                                           \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF3000000, (block));                                                               \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR((render_tile), (tile_flags));                                                       \
        COMBAT_DRAW_PAIR(0xF2000000, (extent));                                                              \
    }

/* Draw the background, five slot palettes, leader icons and bouncing cursor. */
void scenario_draw_legion_slot_order(void)
{
    s32 slot, x, y, bounce;
    s32 left = 58, top = 114;
    u8 **images;
    if (!D_8021965C || !D_801ED5C0)
        return;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
    COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | D_80219648);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    stage_map_load_palette_256((u32)D_80219614);
    for (slot = 0; slot < 56; slot++) {
        LOAD_TILE(D_80219614 + (slot * 480 + 512), 0x07000000, 0, 0x070EF045, 0xF5483C00, 0x003BC004);
        stage_map_draw_icon(40, 94 + slot * 2, 0x5D);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);

    LOAD_TILE(((u8 **)D_801ED5C0)[0x94 / 4], 0x07000000, 0, 0x073FF400, 0xF5400400, 0x0007C1FC);
    for (slot = 0; slot < 5; slot++) {
        /* A marked slot keeps its special palette even under the cursor. */
        if (D_80219664 != -1 && D_80219619[slot])
            stage_map_load_palette_16((u32)D_801F3A10);
        else if (slot == D_8021965D)
            stage_map_load_palette_16((u32)D_80212768);
        else
            stage_map_load_palette_16((u32)D_801F39B0);
        stage_map_draw_icon(left + D_80219560[slot].x + 1, top + D_80219560[slot].y + 1, 0x5C);
    }
    images = ((u8 **)D_801ED5C0);
    for (slot = 0; slot < 5; slot++) {
        u8 *row = D_801969BA[D_8021964C];
        s32 squad = row[slot];
        s32 primary, secondary;
        s32 primary_argument, secondary_argument;
        s32 sheet_class;
        u8 sprite;
        u8 *sheet;
        s32 member_id;
        ScenarioGroup *formation;
        if (squad == 255)
            continue;
        formation = &D_801971F2[squad];
        x = left + D_80219560[slot].x + 8;
        member_id = formation->members[0];
        y = top + D_80219560[slot].y + 14;
        primary = g_player_character_records[member_id].primary_class_id;
        secondary = g_player_character_records[member_id].secondary_class_id;
        sheet_class = primary;
        primary_argument = (u8)primary;
        secondary_argument = (u8)secondary;
        sprite = class_get_icon_index(primary_argument, secondary_argument);
        /*
         * Use the primary sheet class when its related class matches the secondary. Bit
         * 7 of the resolved row chooses between sheets 2 and 0.
         */
        if (D_80187C59[primary_argument][0] != secondary_argument)
            primary = secondary;
        else
            primary = sheet_class;
        sheet_class = primary;
        sheet = (g_class_sprite_table[sheet_class].flags & 0x80) ? images[2] : images[0];
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        stage_map_load_palette_256((u32)(sheet + 512));
        LOAD_TILE(sheet + (sprite * 384 + 1024), 0x07080200, 0x80200, 0x070BF400, 0xF5480400, 0x3C05C);
        stage_map_draw_icon(x, y - 24, 0x5E);
        if (slot == 0) {
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            D_8018F480 = 1;
            COMBAT_DRAW_PAIR(0xE3001001, 0);
            COMBAT_DRAW_PAIR(0xFD100000, (u32)D_801F0BCC);
            COMBAT_DRAW_PAIR(0xF5100000, 0x07080200);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x070D7156);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5100C00, 0x80200);
            COMBAT_DRAW_PAIR(0xF2000000, 0x5C020);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR((0xE4000000 | COMBAT_DRAW_FIELD((x + 22) * 4, 12, 12)) |
                                 COMBAT_DRAW_FIELD((y - 13) * 4, 0, 12),
                             XY_WORD((x + 12) * 4, (y - 22) * 4));
            COMBAT_DRAW_PAIR(0xE1000000, 0x01000000);
            COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            D_8018F480 = 2;
            COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        }
    }
    x = left + D_80219560[D_8021965D].x + 11;
    y = top + D_80219560[D_8021965D].y - 30;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    /* The low nibble tracks displacement from 0 to 5. Bit 7 reverses the step. */
    bounce = D_80219618 & 15;
    stage_map_load_icon_texture((void *)D_80212518, (void *)D_80212410, 16, 32, 2);
    stage_map_draw_icon(x, y + bounce, 0x3F);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    if (D_80219618 & 0x80) {
        if ((--D_80219618 & 15) == 0)
            D_80219618 &= 0x7F;
    } else if ((++D_80219618 & 15) >= 5)
        D_80219618 |= 0x80;
}

#undef LOAD_TILE

/* === Destination colors and cursor movement === */

/*
 * Build the five palette flags for the retained source. Mark slot 0, the source and
 * blocked vacancies. The input handler can still move the cursor onto marked slots.
 */
static void func_001A7700(void)
{
    s32 selected_slot;
    s32 slot;
    bzero(D_80219619, 5);
    D_80219619[0] = 1;
    selected_slot = D_80219664;
    /*
     * A dependent squad below the source rules out every vacancy in the opposite
     * column. Premark both slots there.
     */
    if (selected_slot < 3 && D_80219670[selected_slot + 2] != 0xFF) {
        D_80219619[1 + selected_slot % 2] = 1;
        D_80219619[3 + D_80219664 % 2] = 1;
    }
    for (slot = 1; slot < 5; slot++) {
        u8 member = D_80219670[slot];
        /* Clear occupied destinations because swaps leave both slots filled. */
        if (member != 0xFF) {
            D_80219619[slot] = 0;
        } else if (D_80219664 % 2 == slot % 2 || (slot >= 3 && D_80219670[slot - 2] == member)) {
            /*
             * Here member is 0xFF. The second test detects a vacancy above a lower
             * slot.
             */
            D_80219619[slot] = 1;
        }
    }
    D_80219619[D_80219664] = 1;
}

/*
 * Handle help and one direction at full opacity, queue confirm or cancel, then run the
 * editor update. A completed fade restores map state 4 and the command selection.
 */
void scenario_handle_legion_slot_input(void)
{
    s32 slot;
    s32 previous_slot;
    if (D_8021966C == -100) {
        D_801F0FE1 = map_unit_get_command_menu_mode(g_map_unit_ptrs[(D_801F0DE0 = 4, D_801F3658)]);
        D_801F0FDF = 3;
        D_801F0FE0 = 1;
        return;
    }
    if ((*D_800C4BDC & D_801F0CA0[3]) && func_0005526c(0x300) == 0 && D_80219648 == 0xFF) {
        func_00054e24(0x31012, 0x200, 0x98, 0x70, 0xA8, 0x80, 0x18, 0x64, 0x128, 0x8C);
        func_0015DF10(0x10);
        return;
    }
    /* Panel 0x300 suspends the editor update as well as ordinary input. */
    if (func_0005526c(0x300) != 0) {
        return;
    }
    slot = D_8021965D;
    previous_slot = slot;
    if (D_80219648 == 0xFF) {
        if (D_80219668 == 0) {
            /*
             * Check directions in priority order. Up subtracts two with a floor of
             * zero. Down goes from 0 to 1 or advances within a column.
             */
            if (*D_800C4C4C & 0x800) {
                s32 candidate = slot - 2;
                /* The sign mask keeps nonnegative candidates and clears negative ones. */
                slot = candidate & (~candidate >> 31);
            } else if (*D_800C4C4C & 0x400) {
                if (slot == 0) {
                    slot = 1;
                } else {
                    s32 candidate = slot;
                    if (slot + 2 < 5) {
                        candidate = slot + 2;
                    }
                    slot = candidate;
                }
            } else if (*D_800C4C4C & 0x200) {
                /*
                 * Horizontal input picks the odd or even slot of the current row. From
                 * slot 0 it enters the upper pair.
                 */
                if (slot == 0) {
                    slot = 1;
                } else {
                    s32 odd = slot & 1;
                    slot -= odd == 0;
                }
            } else if (*D_800C4C4C & 0x100) {
                if (slot == 0) {
                    slot = 2;
                } else {
                    slot += slot & 1;
                }
            }
        }
        D_8021965D = slot;
        if (*D_800C4BDC & D_801F0CA0[0]) {
            D_8021966C = 1;
        } else if (*D_800C4BDC & D_801F0CA0[1]) {
            D_8021966C = -1;
        }
        if (slot != previous_slot) {
            func_0015DF10(2);
        }
        {
            u8 *row = D_801969BA[D_8021964C];
            D_801F3618 = row[slot];
        }
    }
    scenario_update_legion_slot_order();
}
