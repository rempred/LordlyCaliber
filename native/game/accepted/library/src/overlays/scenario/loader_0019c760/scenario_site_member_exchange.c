/*
 * Site member exchange. D_8021B39F tracks the menu state. Two nine cell formations share four
 * temporary cells. Cells 0 to 8 belong to the partner D_8021B45C, 9 to 17 to the current squad
 * D_801F3658 and 18 to 21 to neither squad. D_8021B4A8 and D_8021B4C0 hold member IDs and
 * sizes in this order.
 *
 * For move restrictions start at scenario_member_exchange_build_target_messages. Each legal
 * move updates the affected squad records immediately. To tune the consequences of finishing
 * an edit, see func_001A1F84 for carried items and
 * scenario_member_exchange_reduce_field_0c_for_new_members for the per squad divisor.
 */
#include "common/types.h"
#include "game/class_sprite_table.h"
#include "game/army_records.h"
#include "game/character_display_records.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"
#include "game/cold_boot_loader_panels.h"
#include "game/combat_draw_commands.h"
#include "game/dialog134.h"
#include "game/equipment_data.h"
#include "game/map_unit.h"
#include "game/panel_constructor.h"
#include "game/rect_0015f964.h"
#include "game/scenario_19c760.h"
#include "game/scenario_loader_draw.h"
#include "game/stage_site.h"
#include "game/unit_record_lookup.h"

/* Keep the alternate header declarations separate. The code uses the shared character records. */
#define D_801971F2 scenario_item_groups
#define g_player_character_records scenario_item_characters
#include "game/scenario_item_views.h"
#undef g_player_character_records
#undef D_801971F2

struct ShopCategoryRow;

typedef struct {
    u8 *small, *large, *alternate;
    u8 pad0C[0x88];
    u8 *tile, *meter;
} FormationTextures;

extern u8 D_8021B440;

u8 D_8021B441;
void *D_8021B444;
u8 D_8021B45C;
/* State 6 saves five original member IDs and two rows of four comparison values per side. */
u8 D_8021B45D[2][5];
s32 D_8021B468[2][8];
u8 D_8021B4A8[22];
u8 D_8021B4C0[22];
/* Cursor cell, previous card cell and the current squad's original item capacity. */
u8 D_8021B4D6;
u8 D_8021B4D7;
u8 D_8021B4D8;
u8 *D_8021B4DC;
s32 D_8021B50C;

extern u8 D_8021B4F0[];
extern s32 D_8021B508;
extern s32 D_801F3658;
extern s32 D_801F3660;
extern s32 D_801F3618;
extern s32 D_801ED5B0;
extern s32 D_801ED5B4;
extern s32 D_801F0D7C;
extern s32 D_801F0B9C;
extern s32 D_801F0B94;
extern s32 D_801F0B98[];
extern s32 D_801F0B78;
extern s32 D_801F0B7C[];
extern u8 D_80210219;
extern Panel *D_8021B448[];
extern Panel *D_8021B44C;
extern Panel *D_8021B454;
extern s16 D_8021B4E0[];
extern s16 D_8021B4E2;
extern s16 D_8021B4E4;
extern s16 D_8021B4E6;
extern u16 *D_801F0CA0;
extern u16 *D_800C4BDC;
extern u16 *D_800C4C4C;
extern Panel *volatile D_8021B450;
extern u8 D_80197208[][25];
extern u8 D_80210298[];
extern u8 D_80210258[];
extern u8 D_802102B8[];
extern u8 D_80213648[];
extern u8 D_802102D8[];
extern u8 D_80210348[];
extern const u16 D_802113D8[];
extern const u8 D_802110B0[];
#include "game/stage_map_tile_setup.h"
extern u16 g_player_soldier_hp_table[];
extern s32 D_80214F4C;

/* The writable menu state follows the terminator of the second label. */
static u32 s_label_padding = 0;
static u8 D_8021B390[8] = "Soldier";
static u8 D_8021B398[7] = "Thrust";
static u8 D_8021B39F = 0;

static u8 D_8021B3A0 = 0;
static u8 D_8021B3A1 = 0x90;
/*
 * Local cells 0 through 8 share this table across both grids. Each row includes diagonals and
 * stops at -1.
 */
/* Neighbor lists start nine bytes apart. The last list ends at its sentinel. */
static s8 D_8021B3A4[] = {
    1, 3, 4, -1, 0, 0, 0, 0, 0,
    0, 2, 3, 4, 5, -1, 0, 0, 0,
    1, 4, 5, -1, 0, 0, 0, 0, 0,
    0, 1, 4, 6, 7, -1, 0, 0, 0,
    0, 1, 2, 3, 5, 6, 7, 8, -1,
    1, 2, 4, 7, 8, -1, 0, 0, 0,
    3, 4, 7, -1, 0, 0, 0, 0, 0,
    3, 4, 5, 6, 8, -1, 0, 0, 0,
    4, 5, 7, -1,
};

extern const u16 D_80211530[];
extern struct SquadScreenState *D_801ED5C0;
extern u8 *D_801ED5B8;
extern u8 *D_801ED5BC;
extern u8 D_801F39B0[];
extern u8 D_801F3A10[];
extern const u16 D_80212768[];
extern u8 D_801F3A48;
extern u8 D_80191010[];
extern u8 D_80187C59[][72];
extern const u16 D_80212518[];
extern const u8 D_80212410[];
extern u8 D_801969BA[][11];
extern u8 D_801971F1[][25];
extern u8 D_801F365B;
extern u8 D_801971FD[][25];
extern u8 D_8018AA83[][16];
extern u8 D_801971FC[][25];
extern s32 D_801F0DE0;
extern u8 D_801F0FDF;
extern u8 D_801F0FE0;
extern u8 D_801F0FE1;

void *resource_alloc(u32 requested);
void *resource_free(void *pointer);
void stage_map_update_list_cursor(struct ShopCategoryRow *);
void func_0015DF10(u32);
void func_00052284(Panel *);
void stage_squad_compact_items(void *record);
u8 class_get_unit_size(int primary, int secondary);
void bzero(void *, int);
u32 stage_map_calc_squad_item_capacity(s32 source_word);
u8 class_get_item_capacity(int, int);
int class_get_row_attack_id(int, int, int);
u8 attack_resolve_effective_category(u8 *, s32, s32, s32, u8, u16, u16, u16, u16);
void stage_map_draw_hp_pair(s32, s32, u16, u16);
void stage_map_draw_element_icon(s32, s32, s32);
void stage_map_draw_attack_count(s32, s32, s32);
void stage_map_set_draw_alpha(s32 fade);
void panel_draw_selection_cursor(s32 x, s32 y);
void func_00050604(void);
void func_00050614(void);
int class_get_icon_index(int primary, int secondary);
int func_0005c110(int flag);
int stage_squad_get_movement_type(u8 *group);
u8 stage_legion_get_movement_type(u8 *record);
u16 stage_map_calc_preview_magic_attack_power(u8, u8, u8);
u16 stage_map_calc_preview_dexterity_attack_power(u8, u8, u8);
u16 stage_map_calc_preview_physical_attack_power(u8, u8, u8);
u16 stage_map_calc_preview_physical_defense(u8 a, s32 c);
s32 map_unit_get_command_menu_mode(void *u);
s32 func_00131984(void);

static int func_001A1424(void);
static void func_001A1F84(u8 k);
static s32 func_001A2500(u8 u);
static void func_001A26AC(void);
void scenario_member_exchange_open_member_card(u8 k);
static void func_001A2830(u8 k);

/* === Formation panels and cursor movement === */
/* Open the panel for the four temporary holding cells. */
static __inline__ void open_formation(void)
{
    D_8021B450 = func_00051eb0(0, 0, func_001A0264, 40, 100, 280, 220, 20, 100, 300, 220);
    D_8021B450->flags |= 3;
}

/*
 * Finish the current pair. Replace the cards and temporary cells with comparison panels, apply
 * the membership adjustment once and clear both grid selections.
 */
static __inline__ void finish_formation(void)
{
    func_00052284(D_8021B448[0]);
    func_001A2830(2);
    func_001A26AC();
    scenario_member_exchange_reduce_field_0c_for_new_members();
    D_801ED5B0 = -1;
    D_801ED5B4 = -1;
    D_801F0D7C = -1;
    D_801F0B9C = -1;
    D_8021B440 = 12;
    D_8021B39F = 4;
}

/*
 * Project a combined position onto the two grid cursors. Use -2 on the other grid or on both
 * while over a temporary cell.
 */
static __inline__ void show_position(u8 position)
{
    if (position < 9) {
        D_801ED5B0 = position;
        D_801ED5B4 = -2;
    } else if (position < 18) {
        D_801ED5B0 = -2;
        D_801ED5B4 = position - 9;
    } else {
        D_801ED5B0 = -2;
        D_801ED5B4 = -2;
    }
}

/*
 * Update the combined cursor from direction masks and publish both local cursors. Vertical
 * input runs first. The horizontal branch still depends on which region the move started in.
 */
static __inline__ void move_position(void)
{
    u8 position = D_8021B4D6, old_position = position;
    if (position < 18) {
        s32 grid_position = position;
        if (*D_800C4C4C & 0x800) {
            if (position >= 9 ? grid_position >= 12 : grid_position >= 3)
                position -= 3;
        } else if (*D_800C4C4C & 0x400) {
            if (position >= 9 ? grid_position < 15 : grid_position < 6)
                position += 3;
            else {
                /*
                 * Down from 6, 7, 8 lands on 18, 18, 19. From 15, 16, 17 it lands on 20, 20,
                 * 21.
                 */
                s32 projected;
                if (position >= 9)
                    projected = ((s32)position - 12) * 4 / 6 + 18;
                else
                    projected = ((s32)position - 6) * 4 / 6 + 18;
                position = projected;
            }
        }
        /* Cross the gap between grids by seven cells to keep the same row. */
        if (*D_800C4C4C & 0x200) {
            if ((u8)(position % 3) < 2)
                position++;
            else if (position < 9)
                position += 7;
        } else if (*D_800C4C4C & 0x100) {
            if ((u8)(position % 3))
                position--;
            else if (position >= 9)
                position -= 7;
        }
    } else {
        if (*D_800C4C4C & 0x800) {
            /* Up from temporary cells 18 through 21 projects to 6, 8, 15 and 17. */
            s32 row = ((s32)position - 17) * 6 / 4;
            s32 left = row + 5;
            position = position < 20 ? left : row + 11;
        }
        if (*D_800C4C4C & 0x200) {
            if (position < 21)
                position++;
        } else if (*D_800C4C4C & 0x100) {
            if (position > 18)
                position--;
        }
    }
    if (position != old_position)
        func_0015DF10(2);
    D_8021B4D6 = position;
    show_position(position);
}

/* === Exchange state machine === */
/*
 * Advance the menu and return its state, or zero after closing. entries points to the list of
 * squad indices ending at -1. The editor keeps both that allocation and a byte copy until
 * state 15. Closing a card or returning to the list preserves accepted moves.
 */
u8 scenario_update_site_member_exchange(void *entries)
{
    /* The saved registers begin at 0x40, above four unused frame words. */
    s32 frame_space[4];
    s32 *list = entries;
    s32 side, slot, count, answer;
    u8 group, position;
    s32 member;
    switch (D_8021B39F) {
    case 0: {
        s32 *end = list;
        for (count = 0; *end >= 0; count++)
            end++;
        /*
         * Convert the terminator to 0xFF. The first entry is used immediately as a squad
         * index.
         */
        D_8021B4DC = resource_alloc(count + 1);
        for (count = 0; *list >= 0; count++)
            D_8021B4DC[count] = *list++;
        D_8021B4DC[count] = 255;
        /* Four halfwords track selection, first visible entry, visible count and last index. */
        D_8021B4E6 = count - 1;
        D_8021B4E0[0] = D_8021B4E2 = 0;
        if (D_8021B4E6 >= 5)
            D_8021B4E4 = 5;
        else
            D_8021B4E4 = count;
        count = D_8021B4DC[0];
        D_801F0B94 = 158;
        D_801F0B98[0] = 96;
        D_801F0B78 = 82;
        D_801F0B7C[0] = 120;
        answer = -1;
        D_801ED5B0 = answer;
        D_801F3660 = answer;
        D_801ED5B4 = answer;
        D_8021B440 = 0;
        D_8021B39F = 1;
        D_801F3618 = count;
        break;
    }
    case 1:
        if (D_8021B440 == 0) {
            D_8021B448[2] = func_00051eb0(0x400, 0, scenario_member_exchange_draw_partner_list, 84, 124, 92, 132, 32, 84, 144, 172);
            stage_map_update_message_dialog(0x3C, 0, 0, 0, 2, 30);
        } else if (D_8021B440 >= 9) {
            D_80210219 = 0x22;
            D_8021B448[0] = 0;
            D_8021B448[1] = 0;
            D_8021B448[3] = 0;
            D_8021B39F = 2;
        }
        D_8021B440++;
        break;
    case 2:
        /* Dialog 0x3C returns 1 to edit the highlighted pair and 3 to leave the command. */
        answer = stage_map_update_message_dialog(0x3C, 0, 0, 0, 2, 30);
        if (answer == 1) {
            Panel **window_slot = &D_8021B448[2];
            func_00052284(*window_slot);
            D_801F3660 = D_801F3658;
            *window_slot = func_00051eb0(0, 0, func_001A0264, 40, 100, 280, 220, 20, 100, 300, 220);
            D_8021B448[2]->flags |= 3;
            D_8021B39F = 6;
            func_0015DF10(6);
        } else if (answer == 3) {
            D_8021B440 = 0;
            D_8021B39F = 15;
            func_0015DF10(1);
        } else
            stage_map_update_list_cursor((struct ShopCategoryRow *)D_8021B4E0);
        D_8021B45C = D_8021B4DC[D_8021B4E0[0]];
        D_801F3618 = D_8021B45C;
        break;
    case 3:
    case 4:
        /* Either button dismisses the comparison and reopens the partner list. */
        if (*D_800C4BDC & (D_801F0CA0[0] | D_801F0CA0[1])) {
            func_00052284(D_8021B448[0]);
            func_00052284(D_8021B44C);
            D_801F3660 = -1;
            D_8021B440 = 0;
            D_8021B39F = 1;
            func_0015DF10(6);
        }
        break;
    case 5:
        /* Move both formation origins together. The two transition ranges end at 11 and 23. */
        if (D_8021B440 < 12) {
            D_801F0B98[0]++;
            D_801F0B7C[0]++;
            if (D_8021B440 >= 11) {
                open_formation();
                D_8021B39F = 6;
            }
        } else {
            D_801F0B98[0]--;
            D_801F0B7C[0]--;
            if (D_8021B440 >= 23)
                D_8021B39F = 4;
        }
        D_8021B440++;
        break;
    case 6: {
        u8 *members = D_8021B4A8;
        u8 *sizes = D_8021B4C0;
        /*
         * Start with four empty holding cells. Map each occupied squad slot to its cell and
         * charge one size unit per soldier or the class size per character.
         */
        bzero(members, 22);
        bzero(sizes, 22);
        for (side = 0; side < 2; side++) {
            if (side)
                group = D_801F3658;
            else
                group = D_8021B45C;
            for (slot = 0; slot < 5; slot++) {
                member = D_801971F2[group].members[slot];
                if (member) {
                    s32 cell = D_801971F2[group].positions[slot];
                    D_8021B4A8[side * 9 + cell] = member;
                    if (member >= 100)
                        D_8021B4C0[side * 9 + cell] = 1;
                    else
                        D_8021B4C0[side * 9 + cell] = class_get_unit_size(g_player_character_records[member].record.primary_class_id,
                                                                      g_player_character_records[member].record.secondary_class_id);
                }
            }
        }
        /*
         * Snapshot both sides before editing. The upper row depends on direction and the lower
         * row repeats the same member sum in each column.
         */
        for (side = 0; side < 2; side++) {
            if (side)
                group = D_801F3658;
            else
                group = D_8021B45C;
            for (slot = 0; slot < 4; slot++) {
                D_8021B468[side][slot] = scenario_member_exchange_sum_directional_attack_power(group, slot);
                D_8021B468[side][4 + slot] = func_001A2500(group);
            }
            for (slot = 0; slot < 5; slot++)
                D_8021B45D[side][slot] = D_801971F2[group].members[slot];
        }
    }
        /* Only the current side's capacity is saved. Start at the partner's first member. */
        D_8021B4D8 = stage_map_calc_squad_item_capacity((u8)D_801F3658);
        position = D_801971F2[D_8021B45C].positions[0];
        D_8021B508 = -1;
        D_8021B50C = -1;
        D_8021B4D6 = position;
        scenario_member_exchange_open_member_card(0);
        D_8021B39F = 10;
        break;
    case 10:
        if ((*D_800C4BDC & D_801F0CA0[3]) && !func_0005526c(0x300)) {
            func_00054e24(0x31057, 0x200, 152, 112, 168, 128, 24, 100, 296, 140);
            func_0015DF10(16);
        } else if (!func_0005526c(0x300)) {
            /* Process motion before the button test, so a confirm uses the resulting cell. */
            move_position();

            if (*D_800C4BDC & D_801F0CA0[0]) {
                if (D_8021B508 != -1) {
                    /*
                     * A zero message permits the write. A nonzero message leaves the source
                     * held while state 12 displays the reason.
                     */
                    D_8021B441 = D_8021B4F0[D_8021B4D6];
                    if (!D_8021B441) {
                        scenario_member_exchange_apply_move();
                        func_001A2830(1);
                        D_8021B4D7 = D_8021B508;
                        D_8021B508 = -1;
                        D_801F0D7C = -1;
                        D_801F0B9C = -1;
                        func_0015DF10(0);
                    } else {
                        D_8021B39F = 12;
                        func_0015DF10(9);
                    }
                } else {
                    /* Picking an empty source gives sound 9 without opening a dialog. */
                    D_8021B441 = func_001A1424();
                    if (!D_8021B441) {
                        /*
                         * Build the map while D_8021B4D6 still denotes the source, then latch
                         * it in D_8021B508.
                         */
                        scenario_member_exchange_build_target_messages();
                        D_8021B508 = D_8021B4D6;
                        if (D_8021B508 < 9)
                            D_801F0B9C = D_8021B508;
                        else if (D_8021B508 < 18)
                            D_801F0D7C = D_8021B508 - 9;
                        scenario_member_exchange_open_member_card(1);
                        func_0015DF10(6);
                    } else {
                        if (D_8021B441 >= 2) {
                            D_8021B39F = 12;
                        }
                        func_0015DF10(9);
                    }
                }
            } else if (*D_800C4BDC & D_801F0CA0[1]) {
                if (D_8021B508 != -1) {
                    /*
                     * Cancel a pick by returning to its source and retaining the old target
                     * for the closing card.
                     */
                    func_001A2830(1);
                    D_8021B4D7 = D_8021B4D6;
                    D_8021B4D6 = D_8021B508;
                    D_8021B508 = -1;
                    D_801F0D7C = -1;
                    D_801F0B9C = -1;
                    show_position(D_8021B4D6);
                } else {
                    s32 reserve_slot;
                    /*
                     * Do not finish with any unassigned member. Message 0x3E returns to
                     * editing.
                     */
                    for (reserve_slot = 18; reserve_slot < 22; reserve_slot++) {
                        if (D_8021B4A8[reserve_slot]) {
                            D_8021B441 = 0x3E;
                            D_8021B39F = 12;
                            func_0015DF10(9);
                            return D_8021B39F;
                        }
                    }
                    /*
                     * A change to the current squad's item capacity alone triggers dialog
                     * 0x3D.
                     */
                    if ((u16)D_8021B4D8 != (u16)stage_map_calc_squad_item_capacity((u8)D_801F3658)) {
                        D_8021B39F = 11;
                    } else {
                        finish_formation();
                        D_8021B4D7 = D_8021B4D6;
                    }
                }
                func_0015DF10(1);
            }
        }
        break;
    case 12:
        if (stage_map_update_message_dialog(D_8021B441, 0, 0, 0, 1, 112) != 2) {
            D_8021B39F = 10;
            func_0015DF10(6);
        }
        break;
    case 11:
        /* Both dismissal results run the adjustment. Only result 2 waits for more input. */
        if (stage_map_update_message_dialog(0x3D, 0, 0, 0, 2, 112) != 2) {
            func_001A1F84(D_8021B4D8);
            finish_formation();
            func_0015DF10(6);
        }
        break;
    case 15:
        if (D_8021B440 == 0) {
            func_00052284(D_8021B448[2]);
            if (D_8021B448[0])
                func_00052284(D_8021B448[0]);
            if (D_8021B44C)
                func_00052284(D_8021B44C);
            if (D_8021B454)
                func_00052284(D_8021B454);
            D_801F3618 = -1;
        } else if (D_8021B440 >= 9) {
            /*
             * Release both lists and compact carried items for the current and selected
             * squads.
             */
            resource_free(D_8021B4DC);
            D_8021B39F = 0;
            resource_free(D_8021B444);
            stage_squad_compact_items(&g_squad_records[D_801F3658]);
            stage_squad_compact_items(&g_squad_records[D_8021B45C]);
        }
        D_8021B440++;
        break;
    }
    return D_8021B39F;
}

/* === Squad comparison and member cards === */
#define QUARTER(p) ((s32)((u32)(p) << 2))
#define TEX_DELTA(p) ((s16)QUARTER(p) * 8)
#define CLIPPED(p) (TEX_DELTA(p) < 0 ? TEX_DELTA(p) : 0)
#define TEX_FIXED(p) ((u32)(p) << 5)
#define TEXTURED_RECT(x0, y0, x1, y1, s, t)                                                                  \
    {                                                                                                        \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        {                                                                                                    \
            CombatDrawCommand *rectangle = g_display_list_cursor++;                                                     \
            rectangle->first = (0xE4000000 | COMBAT_DRAW_FIELD(CLIP_PIXEL(x1), 12, 12)) |                    \
                               COMBAT_DRAW_FIELD(CLIP_PIXEL(y1), 0, 12);                                     \
            rectangle->second = XY_WORD(CLIP_PIXEL(x0), CLIP_PIXEL(y0));                                     \
        }                                                                                                    \
        COMBAT_DRAW_PAIR(                                                                                    \
            0xE1000000, COMBAT_DRAW_FIELD(TEX_FIXED(s) - ((s16)QUARTER(x0) < 0 ? CLIPPED(x0) : 0), 16, 16) | \
                            COMBAT_DRAW_FIELD(TEX_FIXED(t) - (QUARTER(y0) < 0 ? CLIPPED(y0) : 0), 0, 16));   \
        COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
    }

/*
 * Draw this panel's current values against the state 6 snapshot. Compare the full totals
 * before capping each printed value at 9999. The first panel shows the partner and the second
 * shows the current squad.
 */
void scenario_member_exchange_draw_squad_comparison(Panel *panel, s32 page)
{
    s32 x, y, group, column, current, previous;
    s32 *comparison;
    u8 *base;
    u8 side;
    if (!PANEL_ALPHA(panel, page))
        return;
    x = panel->field2C;
    y = panel->field30;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, page));
    if (panel == D_8021B448[0]) {
        group = D_8021B45C;
        side = 0;
    } else if (panel == D_8021B44C) {
        group = D_801F3658;
        side = 1;
    } else {
        group = D_8021B45C;
        side = 0;
    }
    stage_map_load_digit_sheet();
    base = (u8 *)&D_8021B468;
    comparison = (s32 *)(base + side * sizeof(D_8021B468[0]));
    for (column = 0; column < 4; column++, comparison++) {
        previous = comparison[0];
        current = scenario_member_exchange_sum_directional_attack_power(group, column);
        if (previous < current)
            stage_map_load_palette_16((u32)D_80210298);
        else if (previous > current)
            stage_map_load_palette_16((u32)D_802102B8);
        else
            stage_map_load_palette_16((u32)D_80210258);
        if (current > 9999)
            current = 9999;
        stage_map_draw_signed_digits(x + (34 + 36 * column), y + 15, current, -4);
        /* The second row uses the same sum for all four directions. */
        previous = comparison[4];
        current = func_001A2500(group);
        if (previous < current)
            stage_map_load_palette_16((u32)D_80210298);
        else if (previous > current)
            stage_map_load_palette_16((u32)D_802102B8);
        else
            stage_map_load_palette_16((u32)D_80210258);
        if (current > 9999)
            current = 9999;
        stage_map_draw_signed_digits(x + (34 + 36 * column), y + 27, current, -4);
    }
    /*
     * Color both numbers from the current squad's change, reversing the palette for the
     * partner. Print each squad's own capacity.
     */
    column = (u16)stage_map_calc_squad_item_capacity((u8)D_801F3658);
    if (D_8021B4D8 < column)
        stage_map_load_palette_16((u32)(side ? D_80210298 : D_802102B8));
    else if (column < D_8021B4D8)
        stage_map_load_palette_16((u32)(side ? D_802102B8 : D_80210298));
    else
        stage_map_load_palette_16((u32)D_80210258);
    column = (u16)stage_map_calc_squad_item_capacity((u8)group);
    stage_map_draw_signed_digits(column == 10 ? x + 62 : x + 57, y + 48, column, -2);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
    stage_map_load_icon_texture(D_801F36C0 + 0x80, D_801F0B90 + 0x5D0, 16, 12, 2);
    stage_map_draw_icon(x + 90, y + 45, 0x49);
    /* Use cached movement minus one to index a sheet with three icons per row. */
    if (D_80197208[group][0] - 1 != 255) {
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
        stage_map_load_icon_texture(D_802102D8, D_80210348, 64, 36, 2);
        TEXTURED_RECT(x + 112, y + 45, x + 129, y + 57, ((D_80197208[group][0] - 1) % 3) * 17,
                      ((D_80197208[group][0] - 1) / 3) * 12);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    stage_map_load_icon_texture(D_801F36C0 + 0x2E0, D_801F0B90 + 0x27A8, 16, 8, 2);
    stage_map_draw_icon(x + 43, y + 47, 0x47);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)D_80210258);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    stage_map_load_icon_texture(D_801F36C0 + 0x3A0, D_801F0B90 + 0x2F48, 32, 48, 2);
    stage_map_draw_icon(x + 30, y + 15, 0x26);
    stage_map_draw_icon(x + 30, y + 27, 0x26);
    stage_map_draw_icon(x + 56, y + 48, 0x26);
    stage_map_draw_icon(x + 104, y + 48, 0x26);
    stage_map_load_icon_texture(D_801F36C0 + 0x300, D_801F0B90 + 0x27E8, 16, 8, 4);
    TEXTURED_RECT(x, y + 38, panel->field34, y + 43, 15, 0);
    stage_map_set_scissor(panel->field2C - 8, panel->field30 - 8, panel->field34 + 4, panel->field38 + 4);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    stage_map_load_icon_texture(D_801F36C0 + 0x7E0, D_801F0B90 + 0x5748, 32, 40, 2);
    stage_map_draw_icon(x + 10, y + 14, 0x7A);
    stage_map_draw_icon(x + 10, y + 26, 0x7B);
    stage_map_draw_icon(x + 34, y + 4, 0x7C);
    stage_map_draw_icon(x + 75, y + 4, 0x7F);
    stage_map_draw_icon(x + 109, y + 4, 0x7D);
    stage_map_draw_icon(x + 148, y + 4, 0x7E);
    stage_map_load_icon_texture(D_801F36C0 + 0x800, D_801F0B90 + 0x59C8, 64, 8, 2);
    stage_map_draw_icon(x + 10, y - 6, 0x79);
}

#undef QUARTER
#undef TEX_DELTA
#undef CLIPPED
#undef TEX_FIXED
#undef TEXTURED_RECT

/* Emit a clipped texture rectangle for the formation row on a member card. */
static void func_0019DFE8(s32 x0, s32 y0, s32 x1, s32 y1, s32 s, s32 t) {
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)(0xE7) & ((0x01 << (8)) - 1)) << (24))); _g->second = 0; };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)(0xE4) & ((0x01 << (8)) - 1)) << (24))) | ((unsigned int)(((unsigned int)((((s16)(x1 << 2)) > (0) ? ((s16)(x1 << 2)) : (0))) & ((0x01 << (12)) - 1)) << (12))) | ((unsigned int)(((unsigned int)((((s16)(y1 << 2)) > (0) ? ((s16)(y1 << 2)) : (0))) & ((0x01 << (12)) - 1)) << (0))); _g->second = ((unsigned int)(((unsigned int)((0)) & ((0x01 << (3)) - 1)) << (24))) | ((unsigned int)(((unsigned int)((((s16)(x0 << 2)) > (0) ? ((s16)(x0 << 2)) : (0))) & ((0x01 << (12)) - 1)) << (12))) | ((unsigned int)(((unsigned int)((((s16)(y0 << 2)) > (0) ? ((s16)(y0 << 2)) : (0))) & ((0x01 << (12)) - 1)) << (0))); { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)((0xE1)) & ((0x01 << (8)) - 1)) << (24))); _g->second = (unsigned int)((((unsigned int)(((unsigned int)(((s << 5) - (((s16)(x0 << 2) < 0) ? (((s16)(1 << 10) < 0) ? ((((((s16)(x0 << 2) * (s16)(1 << 10)) >> 7)) > (0) ? ((((s16)(x0 << 2) * (s16)(1 << 10)) >> 7)) : (0))) : ((((((s16)(x0 << 2) * (s16)(1 << 10)) >> 7)) < (0) ? ((((s16)(x0 << 2) * (s16)(1 << 10)) >> 7)) : (0)))) : 0))) & ((0x01 << (16)) - 1)) << (16))) | ((unsigned int)(((unsigned int)(((t << 5) - (((y0 << 2) < 0) ? (((s16)(1 << 10) < 0) ? ((((((s16)(y0 << 2) * (s16)(1 << 10)) >> 7)) > (0) ? ((((s16)(y0 << 2) * (s16)(1 << 10)) >> 7)) : (0))) : ((((((s16)(y0 << 2) * (s16)(1 << 10)) >> 7)) < (0) ? ((((s16)(y0 << 2) * (s16)(1 << 10)) >> 7)) : (0)))) : 0))) & ((0x01 << (16)) - 1)) << (0))))); }; { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)((0xF1)) & ((0x01 << (8)) - 1)) << (24))); _g->second = (unsigned int)((((unsigned int)(((unsigned int)((1 << 10)) & ((0x01 << (16)) - 1)) << (16))) | ((unsigned int)(((unsigned int)((1 << 10)) & ((0x01 << (16)) - 1)) << (0))))); }; };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)(0xE7) & ((0x01 << (8)) - 1)) << (24))); _g->second = 0; };
}

/* Emit a clipped sprite rectangle for a temporary cell. */
static void func_0019E164(s32 x0, s32 y0, s32 x1, s32 y1, s32 s, s32 t) {
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)(0xE7) & ((0x01 << (8)) - 1)) << (24))); _g->second = 0; };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)(0xE4) & ((0x01 << (8)) - 1)) << (24))) | ((unsigned int)(((unsigned int)((((s16)(x1 << 2)) > (0) ? ((s16)(x1 << 2)) : (0))) & ((0x01 << (12)) - 1)) << (12))) | ((unsigned int)(((unsigned int)((((s16)(y1 << 2)) > (0) ? ((s16)(y1 << 2)) : (0))) & ((0x01 << (12)) - 1)) << (0))); _g->second = ((unsigned int)(((unsigned int)((0)) & ((0x01 << (3)) - 1)) << (24))) | ((unsigned int)(((unsigned int)((((s16)(x0 << 2)) > (0) ? ((s16)(x0 << 2)) : (0))) & ((0x01 << (12)) - 1)) << (12))) | ((unsigned int)(((unsigned int)((((s16)(y0 << 2)) > (0) ? ((s16)(y0 << 2)) : (0))) & ((0x01 << (12)) - 1)) << (0))); { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)((0xE1)) & ((0x01 << (8)) - 1)) << (24))); _g->second = (unsigned int)((((unsigned int)(((unsigned int)(((s << 5) - (((s16)(x0 << 2) < 0) ? (((s16)(1 << 10) < 0) ? ((((((s16)(x0 << 2) * (s16)(1 << 10)) >> 7)) > (0) ? ((((s16)(x0 << 2) * (s16)(1 << 10)) >> 7)) : (0))) : ((((((s16)(x0 << 2) * (s16)(1 << 10)) >> 7)) < (0) ? ((((s16)(x0 << 2) * (s16)(1 << 10)) >> 7)) : (0)))) : 0))) & ((0x01 << (16)) - 1)) << (16))) | ((unsigned int)(((unsigned int)(((t << 5) - (((y0 << 2) < 0) ? (((s16)(1 << 10) < 0) ? ((((((s16)(y0 << 2) * (s16)(1 << 10)) >> 7)) > (0) ? ((((s16)(y0 << 2) * (s16)(1 << 10)) >> 7)) : (0))) : ((((((s16)(y0 << 2) * (s16)(1 << 10)) >> 7)) < (0) ? ((((s16)(y0 << 2) * (s16)(1 << 10)) >> 7)) : (0)))) : 0))) & ((0x01 << (16)) - 1)) << (0))))); }; { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)((0xF1)) & ((0x01 << (8)) - 1)) << (24))); _g->second = (unsigned int)((((unsigned int)(((unsigned int)((1 << 10)) & ((0x01 << (16)) - 1)) << (16))) | ((unsigned int)(((unsigned int)((1 << 10)) & ((0x01 << (16)) - 1)) << (0))))); }; };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)(0xE7) & ((0x01 << (8)) - 1)) << (24))); _g->second = 0; };
}

#define LOAD_POSITION_IMAGE()                                                                                \
    {                                                                                                        \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);                                                                \
        COMBAT_DRAW_PAIR(0xFD100000, (u32)D_802113D8);                                                       \
        COMBAT_DRAW_PAIR(0xE8000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);                                                            \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);                                                            \
        COMBAT_DRAW_PAIR(0xFD500000, (u32)D_802110B0);                                                       \
        COMBAT_DRAW_PAIR(0xF5500000, 0x07018060);                                                            \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF3000000, 0x0718F400);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF5400400, 0x18060);                                                               \
        COMBAT_DRAW_PAIR(0xF2000000, 0x7C0C4);                                                               \
    }
#define LOAD_ACTION_STRIP()                                                                                  \
    {                                                                                                        \
        COMBAT_DRAW_PAIR(0xE200001C, 0x504240);                                                              \
        COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);                                                            \
        COMBAT_DRAW_PAIR(0xFD500000, (u32)(D_801F0B90 + 0x5B48));                                            \
        COMBAT_DRAW_PAIR(0xF5500000, 0x07000240);                                                            \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF3000000, 0x0703F800);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF5400200, 0x240);                                                                 \
        COMBAT_DRAW_PAIR(0xF2000000, 0x3C03C);                                                               \
    }
#define LOAD_EMPTY_IMAGE()                                                                                   \
    {                                                                                                        \
        COMBAT_DRAW_PAIR(0xE200001C, 0x504240);                                                              \
        COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);                                                            \
        COMBAT_DRAW_PAIR(0xFD100000, (u32)(D_801F36C0 + 0x2C0));                                             \
        COMBAT_DRAW_PAIR(0xE8000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);                                                            \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xFD500000, (u32)(D_801F0B90 + 0x20E8));                                            \
        COMBAT_DRAW_PAIR(0xF5500000, 0x07040100);                                                            \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF3000000, 0x0735F156);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF5400C00, 0x40100);                                                               \
        COMBAT_DRAW_PAIR(0xF2000000, 0x17C08C);                                                              \
    }
#define MIN_ZERO(v) ((v) < 0 ? (v) : 0)
#define CLIP_X(left, step) ((s16)((left) * 4) < 0 ? MIN_ZERO(((s16)((left) * 4) * (step)) >> 7) : 0)
#define CLIP_Y(top, step) ((top) * 4 < 0 ? MIN_ZERO(((s16)((top) * 4) * (step)) >> 7) : 0)
#define DRAW_IMAGE(left, top, right, bottom, t, dx, dy)                                                      \
    {                                                                                                        \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR((0xE4000000 | COMBAT_DRAW_FIELD(CLIP_PIXEL(right), 12, 12)) |                       \
                             COMBAT_DRAW_FIELD(CLIP_PIXEL(bottom), 0, 12),                                   \
                         XY_WORD(CLIP_PIXEL(left), CLIP_PIXEL(top)));                                        \
        COMBAT_DRAW_PAIR(0xE1000000, COMBAT_DRAW_FIELD(-CLIP_X(left, dx), 16, 16) |                          \
                                         COMBAT_DRAW_FIELD((t) - CLIP_Y(top, dy), 0, 16));                   \
        COMBAT_DRAW_PAIR(0xF1000000, ((u32)(dx) << 16) | (dy));                                              \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
    }
#define DRAW_ACTION_STRIP(adjust)                                                                            \
    {                                                                                                        \
        u8 *palette_base, *palette_address;                                                                  \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(                                                                                    \
            0xFA000000,                                                                                      \
            (PANEL_ALPHA(panel, page) <= 128 ? (0xFFFFFF00u | PANEL_ALPHA(panel, page)) : 0xFFFFFF80u));     \
        palette_base = D_801F36C0;                                                                           \
        LOAD_ACTION_STRIP();                                                                                 \
        palette_address = palette_base + 0x880;                                                              \
        if (adjust)                                                                                          \
            palette_address = palette_base + 0x8A0;                                                          \
        stage_map_load_palette_16((u32)palette_address);                                                                 \
        DRAW_IMAGE(x + 25, y + 26, x + 129, y + 40, 32, 0x88, 0x400);                                        \
        func_000523b4(PANEL_ALPHA(panel, page));                                                             \
    }
/* Local rows 0, 1 and 2 use texture offsets 33, 17 and 0 and attack rows 2, 1 and 0. */
#define SELECT_ROW(pos, tex, action_row)                                                                     \
    {                                                                                                        \
        if ((pos) < 3) {                                                                                     \
            (tex) = 33;                                                                                      \
            (action_row) = 2;                                                                                \
        } else if ((pos) < 6) {                                                                              \
            (tex) = 17;                                                                                      \
            (action_row) = 1;                                                                                \
        } else {                                                                                             \
            (tex) = 0;                                                                                       \
            (action_row) = 0;                                                                                \
        }                                                                                                    \
    }

/*
 * Draw the member under the cursor or the held source on the first card. The second uses the
 * target, retaining the previous cell on release. Temporary cells show member details without
 * a row attack.
 */
void scenario_member_exchange_draw_member_card(Panel *panel, s32 page)
{
    s32 x, y, display_index;
    s32 position;
    s32 member;
    u8 bonus, action;
    s32 row;
    if (!PANEL_ALPHA(panel, page))
        return;
    x = panel->field2C;
    y = panel->field30;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, page));
    if (panel == D_8021B448[0])
        display_index = D_8021B508 != -1 ? D_8021B508 : D_8021B4D6;
    else
        display_index = D_8021B508 == -1 ? D_8021B4D7 : D_8021B4D6;
    member = D_8021B4A8[display_index];
    bonus = 0;
    /*
     * Use the first member's secondary class 0x21 for the grid bonus. This card has no HP or
     * petrification check on that member.
     */
    if (display_index < 9)
        bonus = g_player_character_records[D_801971F2[D_8021B45C].members[0]].record.secondary_class_id == 0x21;
    else if (display_index < 18 &&
             g_player_character_records[D_801971F2[D_801F3658].members[0]].record.secondary_class_id == 0x21)
        bonus = 1;
    /* Local position 9 suppresses the attack strip for all four temporary cells. */
    position = display_index < 18 ? (display_index < 9 ? display_index : display_index - 9) : 9;
    if (member) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
        stage_map_load_icon_texture(D_801F36C0 + 0x2E0, D_801F0B90 + 0x27A8, 16, 8, 2);
        stage_map_draw_icon(x + 35, y + 1, 0x47);
        stage_map_load_digit_sheet();
        if (member >= 100) {
            s32 limit;
            s32 count;
            stage_map_draw_signed_digits(x + 45, y + 2, 1, 1);
            /*
             * Soldier entry zero is maximum HP. Advance the displayed rank at each truncated
             * third, including equality. Show the next threshold as the HP limit.
             */
            limit = D_80190F82.entries[0] / 3;
            count = 1;
            if (D_80190F82.entries[member - 99] >= (u32)(u16)limit) {
                limit = D_80190F82.entries[0] * 2 / 3;
                count = 2;
                if (D_80190F82.entries[member - 99] >= limit) {
                    limit = D_80190F82.entries[0];
                    count = 3;
                }
            }
            stage_map_draw_hp_pair(x + 54, y + 2, g_player_soldier_hp_table[member], limit);
            stage_map_draw_signed_digits(x + 8, y + 2, count, 1);
            stage_map_draw_icon(x + 16, y + 2, 7);
            stage_map_draw_signed_digits(x + 24, y + 2, 3, 1);
            func_0004ef34(D_8021B390, x + 26, y + 10);
            if (position != 9) {
                LOAD_POSITION_IMAGE();
                {
                    SELECT_ROW(position, display_index, row);
                    func_0019DFE8(x + 2, y + 26, x + 25, y + 42, 0, display_index);
                }
                DRAW_ACTION_STRIP(0);
                func_0004ef34(D_8021B398, x + 26, y + 26);
                stage_map_load_digit_sheet();
                stage_map_draw_attack_count(x + 113, y + 31, bonus + 1);
            }
        } else if (member) {
            stage_map_draw_signed_digits(x + 45, y + 2,
                          class_get_item_capacity(g_player_character_records[member].record.primary_class_id,
                                        g_player_character_records[member].record.secondary_class_id),
                          1);
            func_0019DFE8(x + 5, y + 2, x + 19, y + 9, 20, 8);
            stage_map_draw_signed_digits(x + 20, y + 2, g_player_character_records[member].record.level, 2);
            stage_map_draw_hp_pair(x + 54, y + 2, g_player_character_records[member].record.hp, g_player_character_records[member].record.max_hp);
            stage_map_draw_element_icon(x + 4, y + 10, g_player_character_records[member].record.element);
            func_0004ef34(g_player_character_records[member].record.name, x + 26, y + 10);
            if (position != 9) {
                LOAD_POSITION_IMAGE();
                {
                    s32 kind;
                    SELECT_ROW(position, display_index, kind);
                    row = kind;
                }
                func_0019DFE8(x + 2, y + 26, x + 25, y + 42, 0, display_index);
                action = class_get_row_attack_id(g_player_character_records[member].record.primary_class_id,
                                       g_player_character_records[member].record.secondary_class_id, row);
                /*
                 * Resolve the row attack with element and equipment before using its name and
                 * category. Category 3 selects the alternate strip palette.
                 */
                attack_resolve_effective_category(
                    &action, g_player_character_records[member].record.primary_class_id,
                    g_player_character_records[member].record.secondary_class_id, action, g_player_character_records[member].record.element,
                    g_player_character_records[member].record.equipment_slot_0, g_player_character_records[member].record.equipment_slot_1,
                    g_player_character_records[member].record.equipment_slot_2, g_player_character_records[member].record.equipment_slot_3);
                display_index = (u8)attack_get_category(action);
                DRAW_ACTION_STRIP(display_index == 3);
                func_0004ef34(attack_get_name(action), x + 26, y + 26);
                stage_map_load_digit_sheet();
                {
                    u8 extra = 0;
                    /*
                     * Exclude characters with leader bit 0x02 from the extra attack. Soldiers
                     * above use one plus the bonus directly.
                     */
                    if (bonus) {
                        if (g_player_character_records[member].record.status_flags & 2)
                            extra = 0;
                        else
                            extra = 1;
                    }
                    stage_map_draw_attack_count(x + 113, y + 31,
                                  extra + (u8)class_get_row_attack_count(g_player_character_records[member].record.primary_class_id,
                                                            g_player_character_records[member].record.secondary_class_id,
                                                            row));
                }
            }
        }
    } else {
        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        COMBAT_DRAW_PAIR(0xE3001201, 0x2000);
        COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
        COMBAT_DRAW_PAIR(0xFA000000, (PANEL_ALPHA(panel, page) < 81 ? (0xFFFFFF00u | PANEL_ALPHA(panel, page))
                                                                    : 0xFFFFFF50u));
        LOAD_EMPTY_IMAGE();
        DRAW_IMAGE(x, y, x + 144, y + 54, 0, 0x300, 0x300);
    }
    /* A legal target shows two indicators for a swap or one for a vacant destination. */
    if (panel == D_8021B44C && D_8021B508 != -1 && !D_8021B4F0[D_8021B4D6]) {
        stage_map_set_scissor(0, 0, 320, 240);
        COMBAT_DRAW_PAIR(0xDE000000, (u32)&D_801EB1D0);
        if (D_8021B4A8[D_8021B4D6]) {
            stage_map_draw_icon(154, 25, 0x24);
            stage_map_draw_icon(154, 44, 0x25);
        } else
            stage_map_draw_icon(154, 34, 0x25);
    }
}

#undef LOAD_POSITION_IMAGE
#undef LOAD_ACTION_STRIP
#undef LOAD_EMPTY_IMAGE
#undef MIN_ZERO
#undef CLIP_X
#undef CLIP_Y
#undef DRAW_IMAGE
#undef DRAW_ACTION_STRIP
#undef SELECT_ROW

#define D_8021B4E2 D_8021B4E0[1]
#define D_8021B4E4 D_8021B4E0[2]
#define D_8021B4E6 D_8021B4E0[3]
#define NEGATIVE(v) ((v) < 0 ? (v) : 0)
#define CLIP_STEP(v) ((s16)((v) * 4) * 8)

/* Get the vertical coordinate of a visible list row at a 15 pixel pitch. */
static __inline__ s32 row_top(s32 y, s32 start, s32 row) { return y + (start + row * 15); }

/*
 * Draw up to five partner names from member slot zero. The first visible entry offsets the
 * selection test while the visible row determines the cursor height.
 */
void scenario_member_exchange_draw_partner_list(Panel *panel, s32 page)
{
    s32 x, y, row, entry, offset;
    u8 count;
    if (!PANEL_ALPHA(panel, page)) return;
    x = panel->field2C;
    y = panel->field30;
    if ((s8)(D_8021B3A0 & 127) >= 31)
        D_8021B3A0 = (D_8021B3A0 & 128) ^ 128;
    ++D_8021B3A0;
    if (D_8021B3A0 & 128) D_8021B3A1 += 2;
    else D_8021B3A1 -= 2;
    ++D_80214F4C;
    D_80214F4C %= 8;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, page));
    count = D_8021B4E6 + 1 >= 6 ? 5 : D_8021B4E6 + 1;
    for (row = 0; row < count; ++row) {
        entry = row + D_8021B4E2;
        if (D_8021B4E0[0] == entry) {
            stage_map_draw_selection_highlight(panel->field2C, panel->field34,
                          row_top(y, 4, row) + 4, row_top(y, 4, row) + 19, D_8021B3A1);
            stage_map_set_draw_alpha(PANEL_ALPHA(panel, page));
            func_00050604();
            stage_map_load_palette_16((u32)D_80211530);
        }
        func_0004ef34(g_player_character_records[D_801971F2[D_8021B4DC[entry]].members[0]].record.name,
                      x + 14, row_top(y, 4, row) + 4);
        func_00050614();
        if (D_8021B4E0[0] == entry) {
            offset = D_80214F4C < 4 ? D_80214F4C : 7 - D_80214F4C;
            stage_map_set_scissor(panel->field2C - 16, PANEL_RECT(panel, 1), panel->field34, PANEL_RECT(panel, 3));
            panel_draw_selection_cursor(x + offset - 12, row_top(y, 7, row) + 4);
        }
    }
    stage_map_set_scissor(panel->field2C - 8, panel->field30 - 8, panel->field34 + 4, panel->field38 + 4);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
    stage_map_load_icon_texture(D_801F36C0 + 0x800, D_801F0B90 + 0x59C8, 64, 8, 2);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR((0xE4000000 | COMBAT_DRAW_FIELD(CLIP_PIXEL(x + 45), 12, 12)) | COMBAT_DRAW_FIELD(CLIP_PIXEL(y + 5), 0, 12),
                     XY_WORD(CLIP_PIXEL(x + 20), CLIP_PIXEL(y - 3)));
    COMBAT_DRAW_PAIR(0xE1000000,
                     COMBAT_DRAW_FIELD(((s16)((x + 20) * 4) < 0 ? -NEGATIVE(CLIP_STEP(x + 20)) : 0), 16, 16) |
                     COMBAT_DRAW_FIELD(((y - 3) * 4 < 0 ? -NEGATIVE(CLIP_STEP(y - 3)) : 0), 0, 16));
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    if (D_8021B4E4 <= D_8021B4E6)
        func_000535d0(panel, D_8021B4E2, D_8021B4E4, D_8021B4E6,
                      panel->field34 - 4, panel->field30 + 4, panel->field38 - 12);
}

#undef D_8021B4E2
#undef D_8021B4E4
#undef D_8021B4E6
#undef NEGATIVE
#undef CLIP_STEP

/* === Temporary cells and HP display === */
/* Draw the HP meter using frame 0 for equal values and 11 for other zero HP cases. */
static void func_0019FD64(s32 x, s32 y, s32 cur, s32 max) {
    s32 f;
    if (cur == max) {
        f = 0;
    } else if (cur == 0) {
        f = 11;
    } else {
        /* Partial HP uses integer tenths. The divisor requires max of at least 10. */
        f = 9 - cur / (max / 10);
        f = (f < 0) ? 0 : f + 1;
    }
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)(0xE7) & ((0x01 << (8)) - 1)) << (24))); _g->second = 0; };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)(0xE4) & ((0x01 << (8)) - 1)) << (24))) | ((unsigned int)(((unsigned int)((((s16)((x + 18) << 2)) > (0) ? ((s16)((x + 18) << 2)) : (0))) & ((0x01 << (12)) - 1)) << (12))) | ((unsigned int)(((unsigned int)((((s16)((y + 8) << 2)) > (0) ? ((s16)((y + 8) << 2)) : (0))) & ((0x01 << (12)) - 1)) << (0))); _g->second = ((unsigned int)(((unsigned int)((0)) & ((0x01 << (3)) - 1)) << (24))) | ((unsigned int)(((unsigned int)((((s16)(x << 2)) > (0) ? ((s16)(x << 2)) : (0))) & ((0x01 << (12)) - 1)) << (12))) | ((unsigned int)(((unsigned int)((((s16)((y + 1) << 2)) > (0) ? ((s16)((y + 1) << 2)) : (0))) & ((0x01 << (12)) - 1)) << (0))); { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)((0xE1)) & ((0x01 << (8)) - 1)) << (24))); _g->second = (unsigned int)((((unsigned int)(((unsigned int)(((((f / 6) * 640) | 0x20) - (((s16)(x << 2) < 0) ? (((s16)(1 << 10) < 0) ? ((((((s16)(x << 2) * (s16)(1 << 10)) >> 7)) > (0) ? ((((s16)(x << 2) * (s16)(1 << 10)) >> 7)) : (0))) : ((((((s16)(x << 2) * (s16)(1 << 10)) >> 7)) < (0) ? ((((s16)(x << 2) * (s16)(1 << 10)) >> 7)) : (0)))) : 0))) & ((0x01 << (16)) - 1)) << (16))) | ((unsigned int)(((unsigned int)(((((f % 6) << 8) | 0x20) - ((((y + 1) << 2) < 0) ? (((s16)(1 << 10) < 0) ? ((((((s16)((y + 1) << 2) * (s16)(1 << 10)) >> 7)) > (0) ? ((((s16)((y + 1) << 2) * (s16)(1 << 10)) >> 7)) : (0))) : ((((((s16)((y + 1) << 2) * (s16)(1 << 10)) >> 7)) < (0) ? ((((s16)((y + 1) << 2) * (s16)(1 << 10)) >> 7)) : (0)))) : 0))) & ((0x01 << (16)) - 1)) << (0))))); }; { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)((0xF1)) & ((0x01 << (8)) - 1)) << (24))); _g->second = (unsigned int)((((unsigned int)(((unsigned int)((1 << 10)) & ((0x01 << (16)) - 1)) << (16))) | ((unsigned int)(((unsigned int)((1 << 10)) & ((0x01 << (16)) - 1)) << (0))))); }; };
    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)(0xE7) & ((0x01 << (8)) - 1)) << (24))); _g->second = 0; };
}

#define POSITIVE(v) ((v) > 0 ? (v) : 0)
#define EDGE(v) ((u32)POSITIVE((s16)((v) * 4)) & 0xFFF)
#define CLIP_STEP(v) (((s32)(s16)((v) * 4) * 1024) >> 7)

/* A partially clipped glyph advances its texture coordinate by the clipped distance. */
#define NEGATIVE(v) ((v) < 0 ? (v) : 0)

/* Draw a clipped decimal glyph from the digit sheet. */
static __inline__ void draw_digit(s32 digit_x, s32 y, s32 digit)
{
    s32 s, t;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE4000000 | (EDGE(digit_x + 6) << 12) | EDGE(y + 7),
                     (EDGE(digit_x) << 12) | EDGE(y));
    {
        CombatDrawCommand *cmd = g_display_list_cursor++;
        cmd->first = 0xE1000000;
        t = ((digit & 3) << 8) | 32;
        s = (digit / 4) * 256 + 0x520;
        cmd->second = (((u32)(s - ((s16)(digit_x * 4) < 0 ? NEGATIVE(CLIP_STEP(digit_x)) : 0)) << 16) |
                       ((t - (y * 4 < 0 ? NEGATIVE(CLIP_STEP(y)) : 0)) & 0xFFFF));
    }
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/*
 * Draw the magnitude from right to left. Width zero picks one to three places. A negative
 * width suppresses leading zeros but keeps the units digit.
 */
void scenario_member_exchange_draw_digits(s32 x, s32 y, s32 value, s32 digits)
{
    s32 suppress_zero = 0;
    s32 magnitude;
    s32 column, digit_x;

    magnitude = (value >= 0) ? value : (0u - (u32)value);
    if (digits == 0) {
        if (magnitude < 10)
            digits = 1;
        else if (magnitude < 100)
            digits = 2;
        else
            digits = 3;
    } else if (digits < 0) {
        digits = (s32)(0u - (u32)digits);
        suppress_zero = 1;
    }
    value = magnitude;
    digit_x = x + (digits - 1) * 6;
    for (column = 0; column < digits; ++column) {
        s32 digit = value % 10;
        if (((!suppress_zero) | (value != 0)) || column == 0) {
            draw_digit(digit_x, y, digit);
        }
        value /= 10;
        digit_x -= 6;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

#undef POSITIVE
#undef EDGE
#undef CLIP_STEP
#undef NEGATIVE

#define DRAW_SLOT_TILE()                                                                                     \
    {                                                                                                        \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xE200001C, 0x504240);                                                              \
        COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);                                                            \
        COMBAT_DRAW_PAIR(0xFA000000, ((u8)PANEL_ALPHA(panel, page) | 0xFFFFFF00u));                          \
        COMBAT_DRAW_PAIR(0xFD500000, (u32)((FormationTextures *)D_801ED5C0)->tile);                                                 \
        COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);                                                            \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF3000000, 0x073FF400);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF5400400, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF2000000, 0x7C1FC);                                                               \
    }
#define LOAD_SPRITE_PALETTE(address)                                                                         \
    {                                                                                                        \
        COMBAT_DRAW_PAIR(0xFD100000, (u32)(address));                                                        \
        COMBAT_DRAW_PAIR(0xE8000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);                                                            \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
    }
#define LOAD_SPECIAL_SPRITE()                                                                                \
    {                                                                                                        \
        COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);                                                            \
        COMBAT_DRAW_PAIR(0xFD500000, (u32)(textures->small + 0x400 + icon * 0x180));                         \
        COMBAT_DRAW_PAIR(0xF5500000, 0x07080200);                                                            \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF3000000, 0x070BF400);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF5480400, 0x80200);                                                               \
        COMBAT_DRAW_PAIR(0xF2000000, 0x3C05C);                                                               \
    }
#define SET_MEMBER_PALETTE()                                                                                 \
    {                                                                                                        \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xE200001C, 0x504240);                                                              \
        COMBAT_DRAW_PAIR(0xFCFF9BFF, 0xFF34FE7F);                                                            \
        COMBAT_DRAW_PAIR(0xFB000000, 0xFF);                                                                  \
        COMBAT_DRAW_PAIR(0xFD100000, (u32)(palette + 0x200));                                                \
        COMBAT_DRAW_PAIR(0xE8000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);                                                            \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
    }
#define LOAD_MEMBER_SPRITE(image)                                                                            \
    {                                                                                                        \
        COMBAT_DRAW_PAIR(0xFD500000, (u32)(image + 0x400 + icon * 0x180));                                   \
        COMBAT_DRAW_PAIR(0xF5500000, 0x07080200);                                                            \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF3000000, 0x070BF400);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF5480400, 0x80200);                                                               \
        COMBAT_DRAW_PAIR(0xF2000000, 0x3C05C);                                                               \
    }
#define LOAD_LARGE_SPRITE()                                                                                  \
    {                                                                                                        \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xFD100000, (u32)(large_palette + 0x200));                                          \
        COMBAT_DRAW_PAIR(0xE8000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);                                                            \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF0000000, 0x073FC000);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xE200001C, 0x504240);                                                              \
        COMBAT_DRAW_PAIR(0xFCFF9BFF, 0xFF34FE7F);                                                            \
        COMBAT_DRAW_PAIR(0xFB000000, 0xFF);                                                                  \
        COMBAT_DRAW_PAIR(0xFD500000, (u32)(textures->large + 0x400 + icon * 0x380));                         \
        COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);                                                            \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF3000000, 0x071BF200);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF5480800, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF2000000, 0x7C06C);                                                               \
    }
#define LOAD_METER()                                                                                         \
    {                                                                                                        \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xFD100000, (u32)((FormationTextures *)D_801ED5C0)->meter);                                                \
        COMBAT_DRAW_PAIR(0xE8000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);                                                            \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xFD500000, (u32)(((FormationTextures *)D_801ED5C0)->meter + 0x20));                                       \
        COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);                                                            \
        COMBAT_DRAW_PAIR(0xE6000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF3000000, 0x073FF200);                                                            \
        COMBAT_DRAW_PAIR(0xE7000000, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF5400800, 0);                                                                     \
        COMBAT_DRAW_PAIR(0xF2000000, 0xFC0FC);                                                               \
    }
#define SET_CURSOR_MODE()                                                                                    \
    {                                                                                                        \
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);                                                       \
        COMBAT_DRAW_PAIR(0xE3000C00, 0);                                                                     \
    }

/*
 * Draw temporary cells 21 through 18, advancing 38 pixels right and 12 up per cell. When a
 * source is held, its marker and blocked targets take precedence over the cursor palette.
 */
void func_001A0264(Panel *panel, s32 page)
{
    s32 slot, x, y;
    if (!PANEL_ALPHA(panel, page))
        return;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, page));
    x = 124;
    y = 185;
    for (slot = 0; slot < 4; y -= 12, x += 38, slot++) {
        DRAW_SLOT_TILE();
        if (D_8021B508 != -1 && ((21 - slot) == D_8021B508 || D_8021B4F0[21 - slot]))
            stage_map_load_palette_16((u32)D_801F3A10);
        else if (D_8021B4D6 == 21 - slot)
            stage_map_load_palette_16((u32)D_80212768);
        else
            stage_map_load_palette_16((u32)D_801F39B0);
        stage_map_draw_icon(x, y, 0x5C);
    }
    x = 124;
    y = 185;
    for (slot = 21; slot >= 18; x += 38, y -= 12, slot--) {
        u8 member = D_8021B4A8[slot];
        FormationTextures *textures;
        if (member) {
            u8 icon, size;
            u8 primary, secondary, sheet_class;
            s32 primary_arg, secondary_arg;
            u8 *palette, *large_palette;
            textures = ((FormationTextures *)D_801ED5C0);
            if (member >= 100) {
                icon = func_00040FF4(0, member) - 1;
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
                COMBAT_DRAW_PAIR(0xFCFF9BFF, 0xFF34FE7F);
                COMBAT_DRAW_PAIR(0xFB000000, 0xFF);
                /* Soldier status bit 0x04 selects the alternate palette. */
                if ((D_80191010[member] >> 2) & 1) {
                    LOAD_SPRITE_PALETTE(D_801ED5BC);
                } else {
                    LOAD_SPRITE_PALETTE(textures->small + 0x200);
                }
                LOAD_SPECIAL_SPRITE();
                func_0019E164(x + 7, y - 11, x + 23, y + 13, 0, 0);
            } else {
                /*
                 * The palette tests only the low HP byte before checking petrification. The
                 * meter below reads the full halfword.
                 */
                u8 hp_low = (u8)g_player_character_records[member].record.hp;
                u8 variant = g_player_character_records[member].record.status_flags & 4;
                primary = g_player_character_records[member].record.primary_class_id;
                secondary = g_player_character_records[member].record.secondary_class_id;
                sheet_class = primary;
                primary_arg = (u8)primary;
                secondary_arg = (u8)secondary;
                size = class_get_unit_size(primary_arg, secondary_arg);
                icon = class_get_icon_index(primary_arg, secondary_arg);
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                switch (size) {
                case 1:
                    if (D_80187C59[primary_arg][0] != secondary_arg)
                        primary = secondary;
                    else
                        primary = sheet_class;
                    sheet_class = primary;
                    if (!hp_low) {
                        palette = D_801ED5B8;
                        if (g_class_sprite_table[sheet_class].flags & 0x80)
                            palette += 0x400;
                    } else if (variant) {
                        palette = D_801ED5BC;
                        if (g_class_sprite_table[sheet_class].flags & 0x80)
                            palette += 0x400;
                    } else
                        palette = g_class_sprite_table[sheet_class].flags & 0x80 ? textures->alternate : textures->small;
                    SET_MEMBER_PALETTE();
                    palette = g_class_sprite_table[sheet_class].flags & 0x80 ? textures->alternate : textures->small;
                    LOAD_MEMBER_SPRITE(palette);
                    func_0019E164(x + 7, y - 11, x + 23, y + 13, 0, 0);
                    break;
                case 2:
                    if (!hp_low)
                        large_palette = D_801ED5B8 + 0x800;
                    else if (variant)
                        large_palette = D_801ED5BC + 0x800;
                    else
                        large_palette = textures->large;
                    LOAD_LARGE_SPRITE();
                    func_0019E164(x - 1, y - 15, x + 31, y + 13, 0, 0);
                }
            }
        }
        /*
         * Stage flag 0x27 hides meters and digits. Zero HP hides a soldier's meter, while a
         * character can still show an empty meter.
         */
        if (!func_0005c110(0x27) && member) {
            u16 current, maximum, visible;

            LOAD_METER();
            visible = 1;
            if (member >= 100) {
                current = g_player_soldier_hp_table[member];
                maximum = D_80190F82.pool.maximum;
                visible = current != 0;
            } else {
                current = g_player_character_records[member].record.hp;
                maximum = g_player_character_records[member].record.max_hp;
            }
            if (visible) {
                func_0019FD64(x + 7, y + 8, current, maximum);
                if (current)
                    scenario_member_exchange_draw_digits(x + 7, y + 5, current, -3);
            }
        }
    }
    if (D_8021B4D6 >= 18) {
        int offset;
        s32 bob, left, top;
        SET_CURSOR_MODE();
        offset = 21 - D_8021B4D6;
        left = 135 + offset * 38;
        top = 155 - offset * 12;
        bob = D_801F3A48 & 15;
        stage_map_load_icon_texture((void *)D_80212518, (void *)D_80212410, 16, 32, 2);
        stage_map_draw_icon(left, top + bob, 0x3F);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}

#undef DRAW_SLOT_TILE
#undef LOAD_SPRITE_PALETTE
#undef LOAD_SPECIAL_SPRITE
#undef SET_MEMBER_PALETTE
#undef LOAD_MEMBER_SPRITE
#undef LOAD_LARGE_SPRITE
#undef LOAD_METER
#undef SET_CURSOR_MODE

/* === Destination eligibility === */
/*
 * Compare unit_index's soldiers with its legion's occupied links after the anchor. Return 1
 * for more soldiers than links. Otherwise return 2 if other_index names a squad containing a
 * soldier, or 0 if it does not. A temporary endpoint supplies -1.
 */
int scenario_member_exchange_check_legion_soldiers(int unit_index, int other_index)
{
    u8 *members = D_801969BA[func_0012E968(g_map_unit_ptrs[unit_index])];
    u8 *slots = D_801971F2[unit_index].members;
    u8 large_count = 0, member_count = 0;
    int slot;
    int has_large;

    /*
     * large_count counts IDs at least 100, independent of class size. Link 0 is the anchor and
     * 0xFF marks unused links.
     */
    for (slot = 0; slot < 5; slot++) {
        if (slots[slot] >= 100)
            large_count++;
        if (slot != 0 && members[slot] != 255)
            member_count++;
    }
    if (large_count <= member_count) {
        if (other_index < 0) return 0;
        slots = D_801971F2[other_index].members;
        has_large = 0;
        for (slot = 0; slot < 5; slot++) {
            if (slots[slot] >= 100)
                has_large = 1;
        }
        return has_large * 2;
    }
    return 1;
}

/*
 * Return 1 for a conflicting neighbor of slot, else 0. Mode 1 detects sizes above one. Other
 * modes detect any occupied neighbor except the source cursor. Temporary cells have no
 * neighbors.
 */
int scenario_member_exchange_has_neighbor_conflict(u8 slot, u8 mode)
{
    s8 base;
    int i;
    s8 *neighbors;
    if (slot < 9)
        base = 0;
    else if (slot < 18)
        base = 9;
    else
        return 0;
    /* Translate the list's local indices back into the same grid as slot. */
    neighbors = &D_8021B3A4[(slot - base) * 9];
    if (mode == 1) {
        for (i = 0; neighbors[i] != -1; i++) {
            if (D_8021B4C0[neighbors[i] + base] > mode)
                return 1;
        }
    } else {
        for (i = 0; neighbors[i] != -1; i++) {
            if (D_8021B4D6 != neighbors[i] + base && D_8021B4C0[neighbors[i] + base])
                return 1;
        }
    }
    return 0;
}

/* Return 1 for an empty source or 0 for a selectable member. */
static int func_001A1424(void) {
    return D_8021B4A8[D_8021B4D6] == 0;
}

/* Map a combined cell to its squad index or -1 for a temporary cell. */
static __inline__ s32 slot_group(s32 slot)
{
    if (slot < 9)
        return D_8021B45C;
    if (slot < 18)
        return D_801F3658;
    return -1;
}

/*
 * Compute the rejection message for every destination before picking up the member at
 * D_8021B4D6. A zero in D_8021B4F0 permits the move. The five member slots and the summed size
 * limit of five are separate constraints. Review both directions of a swap when changing
 * either the size or spacing rules.
 */
void scenario_member_exchange_build_target_messages(void)
{
    int slot;
    s32 selected_group;
    u8 selected_member, selected_size;
    u8 left, right;
    if (D_8021B4D6 < 9)
        selected_group = D_8021B45C;
    else if (D_8021B4D6 < 18)
        selected_group = D_801F3658;
    else
        selected_group = -1;
    slot = 0;
    left = 0;
    right = 0;
    selected_member = D_8021B4A8[D_8021B4D6];
    selected_size = D_8021B4C0[D_8021B4D6];
    /*
     * Sum sizes without the picked cell. The prospective target still contributes to its own
     * grid's total.
     */
    for (; slot < 9; slot++) {
        if (slot != D_8021B4D6)
            left += D_8021B4C0[slot];
        if (slot + 9 != D_8021B4D6)
            right += D_8021B4C0[slot + 9];
    }
    bzero(D_8021B4F0, 22);
    for (slot = 0; slot < 22; slot++) {
        u8 flags = 0;
        u8 crosses = 0;
        s32 group;
        s32 need_check;
        u8 member, size, status;
        /*
         * Only a move between the two real grids sets crosses. Temporary endpoints have
         * separate checks.
         */
        if (slot < 18 && D_8021B4D6 < 18)
            crosses = slot / 9 != (u8)(D_8021B4D6 / 9);
        if (slot == D_8021B4D6)
            flags |= 16;

        group = slot_group(slot);
        member = D_8021B4A8[slot];
        size = D_8021B4C0[slot];
        /*
         * A target character with leader bit 0x02 cannot be displaced across grids or by a
         * temporary source.
         */
        if (((member != 0) & (member < 100)) && (g_player_character_records[member].record.status_flags & 2)) {
            if (crosses || D_8021B4D6 >= 18)
                flags |= 8;
        }
        if (selected_size == 1) {
            /*
             * Only the size 1 branch checks the source leader bit. For a soldier leaving a
             * legion anchor, require a surplus or another soldier in the target cell.
             */
            if (((selected_member >= 100) & (selected_group >= 0)) && (D_801971F1[selected_group][0] & 2)) {
                need_check = crosses | (slot >= 18);
                if (need_check && (u8)scenario_member_exchange_check_legion_soldiers(selected_group, group) != 1 && member < 100)
                    flags |= 32;
            } else if (((selected_member != 0) & (selected_member < 100)) &&
                       (g_player_character_records[selected_member].record.status_flags & 2)) {
                need_check = crosses | (slot >= 18);
                if (need_check)
                    flags |= 8;
            }
            if (!size) {
                /*
                 * Size 1 into a vacancy fails at exactly five or next to a larger member.
                 * Vacant temporary cells bypass both tests.
                 */
                if (slot < 9) {
                    if (left == 5)
                        flags |= 1;
                    else if ((u8)scenario_member_exchange_has_neighbor_conflict(slot, selected_size))
                        flags |= 4;
                } else if (slot < 18) {
                    if (right == 5)
                        flags |= 1;
                    else if ((u8)scenario_member_exchange_has_neighbor_conflict(slot, selected_size))
                        flags |= 4;
                }
            } else if (size == 1) {
                /*
                 * Check a displaced anchor soldier in reverse. On a crossing, result 0 blocks
                 * and result 2 requires a picked soldier. Equal sizes need no further size
                 * test.
                 */
                if (member >= 100 && (group >= 0 && (D_801971F1[group][0] & 2))) {
                    if (crosses) {
                        status = scenario_member_exchange_check_legion_soldiers(group, selected_group);
                        if (!status)
                            flags |= 32;
                        else if (status == 2) {
                            if (selected_member < 100)
                                flags |= 32;
                        }
                    } else if (slot >= 18 || D_8021B4D6 >= 18) {
                        if ((u8)scenario_member_exchange_check_legion_soldiers(group, selected_group) != 1 && selected_member < 100)
                            flags |= 32;
                    }
                }
            } else {
                /*
                 * The larger target would return to the source. A total of four blocks that
                 * return across grids or from a temporary destination. Within a grid the
                 * cutoff here is five.
                 */
                if (D_8021B4D6 < 9) {
                    if (crosses) {
                        if (left >= 4)
                            flags |= 1;
                    } else if (left >= 5 || ((left >= 4) & (slot >= 18)))
                        flags |= 1;
                } else if (D_8021B4D6 < 18) {
                    if (crosses) {
                        if (right >= 4)
                            flags |= 1;
                    } else if (right >= 5 || ((right >= 4) & (slot >= 18)))
                        flags |= 1;
                }
                /* Test clearance at the source for the returning member. */
                if ((u8)scenario_member_exchange_has_neighbor_conflict(D_8021B4D6, size))
                    flags |= 2;
            }
        } else if (!size) {
            /*
             * A larger source needs a destination total below four and no occupied neighbors
             * when entering an empty grid cell.
             */
            if (slot < 9) {
                if (left >= 4)
                    flags |= 1;
                else if ((u8)scenario_member_exchange_has_neighbor_conflict(slot, selected_size))
                    flags |= 2;
            } else if (slot < 18) {
                if (right >= 4)
                    flags |= 1;
                else if ((u8)scenario_member_exchange_has_neighbor_conflict(slot, selected_size))
                    flags |= 2;
            }
        } else if (size == 1) {
            /*
             * Replacing size 1 with a larger member fails at five. The else belongs to the
             * second grid test, so only a full second grid skips the following checks.
             */
            if ((slot < 9) & (left >= 5))
                flags |= 1;
            if (((unsigned)(slot - 9) < 9) & (right >= 5))
                flags |= 1;
            else {
                if (member >= 100 && (group >= 0 && (D_801971F1[group][0] & 2))) {
                    if (crosses) {
                        status = scenario_member_exchange_check_legion_soldiers(group, selected_group);
                        if (!status)
                            flags |= 32;
                        else if (status == 2) {
                            if (selected_member < 100)
                                flags |= 32;
                        } else if (status != 2 && (u8)scenario_member_exchange_has_neighbor_conflict(slot, selected_size))
                            flags |= 2;
                    } else if (slot >= 18 || D_8021B4D6 >= 18) {
                        if ((u8)scenario_member_exchange_check_legion_soldiers(group, selected_group) != size) {
                            if (selected_member < 100)
                                flags |= 32;
                        } else if ((u8)scenario_member_exchange_has_neighbor_conflict(slot, selected_size))
                            flags |= 2;
                    }
                }
                /*
                 * Check spacing even after the soldier tests. Two larger members bypass this
                 * entire size 1 target branch.
                 */
                if ((u8)scenario_member_exchange_has_neighbor_conflict(slot, selected_size))
                    flags |= 2;
            }
        }
        /*
         * Keep the first reason in priority order. Messages 0x36 through 0x3B cover total
         * size, occupied neighbor, large neighbor, leader, same cell and legion soldier
         * respectively.
         */
        if (flags) {
            if (flags & 1)
                flags = 0x36;
            else if (flags & 2)
                flags = 0x37;
            else if (flags & 4)
                flags = 0x38;
            else if (flags & 8)
                flags = 0x39;
            else if (flags & 16)
                flags = 0x3A;
            else if (flags & 32)
                flags = 0x3B;
        }
        D_8021B4F0[slot] = flags;
    }
}

/* === Applying moves and adjusting carried items === */
/*
 * Apply the approved move from D_8021B508 to D_8021B4D6. Resolve both endpoints before writing
 * either one. Temporary cells have no squad record and participate through the two cell caches
 * only.
 */
void scenario_member_exchange_apply_move(void)
{
    int slots[2], groups[2], replacements[2];
    u8 members[2], positions[2], new_positions[2];
    int side, slot;
    u8 old_member, old_type;
    members[0] = D_8021B4A8[D_8021B508];
    members[1] = D_8021B4A8[D_8021B4D6];
    positions[0] = D_8021B508;
    positions[1] = D_8021B4D6;
    if (D_8021B508 < 9) groups[0] = D_8021B45C;
    else if (D_8021B508 < 18) {
        groups[0] = D_801F3658;
        positions[0] = D_8021B508 - 9;
    } else groups[0] = -1;
    if (D_8021B4D6 < 9) groups[1] = D_8021B45C;
    else if (D_8021B4D6 < 18) {
        groups[1] = D_801F3658;
        positions[1] -= 9;
    } else groups[1] = -1;

    /* Here side 0 is the source and side 1 is the destination, regardless of grid. */
    for (side = 0; side < 2; side++) {
        slots[side] = -1;
        for (slot = 0; slot < 5; slot++) {
            if (groups[side] < 0) continue;
            if (groups[0] == groups[1]) {
                /*
                 * Within one squad change positions only. A replacement of -1 preserves the
                 * member ID.
                 */
                if (members[side]) {
                    if (D_801971F2[groups[side]].members[slot] != members[side]) continue;
                    slots[side] = slot;
                    replacements[side] = -1;
                    new_positions[side] = positions[1 - side];
                } else slots[side] = -1;
            } else if (members[side]) {
                /*
                 * Across groups reuse the outgoing slot. Clear its position if the other cell
                 * is empty.
                 */
                if (D_801971F2[groups[side]].members[slot] != members[side]) continue;
                slots[side] = slot;
                replacements[side] = members[1 - side];
                if (!members[1 - side]) new_positions[side] = 0;
                else new_positions[side] = positions[side];
            } else {
                /* An empty cell in the receiving squad takes the first free member slot. */
                if (D_801971F2[groups[side]].members[slot]) continue;
                slots[side] = slot;
                replacements[side] = members[1 - side];
                new_positions[side] = positions[side];
            }
            break;
        }
    }
    for (side = 0; side < 2; side++) {
        if (slots[side] != -1) {
            if (replacements[side] >= 0)
                D_801971F2[groups[side]].members[slots[side]] = replacements[side];
            D_801971F2[groups[side]].positions[slots[side]] = new_positions[side];
        }
    }
    /* Always exchange both IDs and sizes, including moves between two temporary cells. */
    old_member = D_8021B4A8[D_8021B4D6];
    old_type = D_8021B4C0[D_8021B4D6];
    D_8021B4A8[D_8021B4D6] = D_8021B4A8[D_8021B508];
    D_8021B4C0[D_8021B4D6] = D_8021B4C0[D_8021B508];
    D_8021B4A8[D_8021B508] = old_member;
    D_8021B4C0[D_8021B508] = old_type;

    /*
     * Refresh movement at each real endpoint, then update the linked legion for unit bit 0x40.
     */
    for (side = 0; side < 2; side++) {
        if (groups[side] >= 0) {
            MapUnit *unit;
            g_squad_records[groups[side]].field_18 = stage_squad_get_movement_type((u8 *)&g_squad_records[groups[side]]);
            unit = g_map_unit_ptrs[groups[side]];
            unit->unit_kind = g_squad_records[groups[side]].field_18;
            if (unit->flags & 0x40) {
                LegionRecord *record = &g_legion_records[func_0012E968(unit)];
                record->move_type = stage_legion_get_movement_type((u8 *)record);
            }
        }
    }
}

/*
 * Adjust carried items using the original current capacity k.
 * stage_map_calc_squad_item_capacity supplies the two new boundaries. Swap one pair
 * per unit of change, including empty bytes. The loops trust the boundaries to stay
 * within the item arrays.
 */
static void func_001A1F84(u8 k) {
    s32 cnt[2];
    u8 t;
    s32 d;
    s32 a;
    s32 b;
    s32 j;
    cnt[0] = (u16)stage_map_calc_squad_item_capacity(D_801F365B);
    cnt[1] = (u16)stage_map_calc_squad_item_capacity(D_8021B45C);
    d = k - cnt[0];
    /* A loss of d swaps backwards from the old current end and the new partner end. */
    if (d > 0) {
        a = k - 1;
        b = cnt[1] - 1;
        for (j = 0; j < d; j++) {
            t = D_801971FD[D_8021B45C][b];
            D_801971FD[D_8021B45C][b] = D_801971FD[D_801F3658][a];
            D_801971FD[D_801F3658][a] = t;
            a--;
            b--;
        }
    } else {
        /*
         * A gain starts at the old current boundary and the new partner boundary. With no
         * change this loop runs zero times.
         */
        a = k;
        b = cnt[1];
        for (j = -d; j > 0; j--) {
            t = D_801971FD[D_8021B45C][b];
            D_801971FD[D_8021B45C][b] = D_801971FD[D_801F3658][a];
            D_801971FD[D_801F3658][a] = t;
            b++;
            a++;
        }
    }
    stage_squad_compact_items((u8 *)&g_squad_records[D_801F3658]);
    stage_squad_compact_items((u8 *)&g_squad_records[D_8021B45C]);
}

/* === Comparison values and membership adjustment === */
/*
 * Return the attack preview for group_index viewed from direction 0 through 3. Each occupied
 * slot contributes its eligible preview amount times its row attack count including the slot
 * bonus. No opponent is used in this sum.
 */
s32 scenario_member_exchange_sum_directional_attack_power(u8 group_index, u8 direction)
{
    s32 slot;
    u8 primary, secondary, action, member, position;
    u8 forward_position;
    u8 column;
    s32 action_type;
    s32 amount;
    s32 attacks;
    u8 leader_bonus;
    s32 total;
    total = 0;
    leader_bonus = g_player_character_records[D_801971F2[group_index].members[0]].record.secondary_class_id == 0x21;
    for (slot = 0; slot < 5; slot++) {
        member = D_801971F2[group_index].members[slot];
        position = D_801971F2[group_index].positions[slot];
        if (member) {
            /*
             * Soldiers use class pair (1,1) for the row lookups. The element and equipment
             * reads below still use the original member ID.
             */
            if (member >= 100) {
                primary = secondary = 1;
            } else {
                primary = g_player_character_records[member].record.primary_class_id;
                secondary = g_player_character_records[member].record.secondary_class_id;
            }
            {
                forward_position = position;
                column = position;
                /*
                 * For local row r and column c, directions 0, 1, 2 and 3 use attack rows 2 -
                 * r, r, c and 2 - c respectively.
                 */
                switch (direction) {
                case 0:
                    if (forward_position < 3)
                        position = 2;
                    else if (forward_position < 6)
                        position = 1;
                    else
                        position = 0;
                    break;
                case 1:
                    if (forward_position < 3)
                        position = 0;
                    else if (forward_position < 6)
                        position = 1;
                    else
                        position = 2;
                    break;
                case 2:
                    forward_position = (u8)(forward_position % 3U);
                    if (forward_position == 0)
                        position = 0;
                    else if (forward_position == 1)
                        position = 1;
                    else
                        position = 2;
                    break;
                case 3:
                    column = (u8)(column % 3U);
                    if (column == 0)
                        position = 2;
                    else if (column == 1)
                        position = 1;
                    else
                        position = 0;
                    break;
                }
            }
            action = class_get_row_attack_id(primary, secondary, position);
            attack_resolve_effective_category(
                &action, primary, secondary, action, g_player_character_records[member].record.element,
                g_player_character_records[member].record.equipment_slot_0, g_player_character_records[member].record.equipment_slot_1,
                g_player_character_records[member].record.equipment_slot_2, g_player_character_records[member].record.equipment_slot_3);
            action_type = (u8)attack_get_category(action);
            /*
             * Only values 1 and 2 at D_8018AA83 for the resolved action contribute. Its
             * category chooses magic (3), dexterity (4 or 5) or physical power (other).
             */
            if ((u32)(D_8018AA83[action][0] - 1) < 2) {
                switch (action_type) {
                case 3:
                    amount = stage_map_calc_preview_magic_attack_power(0, member, position);
                    break;
                case 4:
                case 5:
                    amount = stage_map_calc_preview_dexterity_attack_power(0, member, position);
                    break;
                default:
                    amount = stage_map_calc_preview_physical_attack_power(0, member, position);
                    break;
                }
            } else
                amount = 0;
            /*
             * This preview awards one extra attack to slots 1 through 4 when slot zero has
             * secondary class 0x21. The card uses the character leader bit instead.
             */
            attacks = slot != 0;
            attacks &= leader_bonus;
            attacks += (u8)class_get_row_attack_count(primary, secondary, position);
            total += amount * attacks;
        }
    }
    return total;
}

/*
 * Return the sum of stage_map_calc_preview_physical_defense(0, id) over occupied slots
 * of squad u. This comparison value has no direction input.
 */
static s32 func_001A2500(u8 u) {
    s32 sum = 0;
    s32 i;
    u8 *r = D_801971F2[u].members;
    for (i = 0; i < 5; i++) {
        if (r[i] != 0) {
            sum += stage_map_calc_preview_physical_defense(0, r[i]);
        }
    }
    return sum;
}

/*
 * Apply the field_0C reduction independently to each squad at finish. Count current character
 * IDs in slots 1 through 4 absent from all four original slots on that side. Reordering
 * existing members costs nothing. Slot zero, soldiers and empty slots are excluded.
 */
void scenario_member_exchange_reduce_field_0c_for_new_members(void)
{
    int side, slot, other_slot;
    for (side = 0; side < 2; side++) {
        u8 index = !side ? D_8021B45C : D_801F365B;
        u8 missing = 0;
        for (slot = 1; slot < 5; slot++) {
            u8 member = D_801971F2[index].members[slot];
            if ((member == 0) | (member >= 100))
                continue;
            for (other_slot = 1; other_slot < 5; other_slot++) {
                if (member == D_8021B45D[side][other_slot])
                    break;
            }
            if (other_slot >= 5)
                missing++;
        }
        /*
         * For m newcomers divide the byte once by 2 * m, dropping the remainder. For example,
         * 95 becomes 47 for one newcomer or 23 for two. Zero newcomers leave it unchanged.
         */
        if (missing)
            D_801971FC[index][0] /= 2 * missing;
    }
}

/* === Panel lifetime and site command === */
/* Open the two comparison panels, partner first and current squad second. */
static void func_001A26AC(void) {
    D_8021B448[0] = func_00051eb0(0, 0, scenario_member_exchange_draw_squad_comparison,
        0x120, 0x16, 0x128, 0x1E, 0x74, 0x16, 0x128, 0x52);
    D_8021B44C = func_00051eb0(0, 0, scenario_member_exchange_draw_squad_comparison,
        0x18, 0xD6, 0x20, 0xDE, 0x18, 0xA2, 0xCC, 0xDE);
}

/* Open the source card for k equal to zero or the target card otherwise. */
void scenario_member_exchange_open_member_card(u8 k) {
    if (k == 0) {
        D_8021B448[0] = func_00051eb0(0, 0, scenario_member_exchange_draw_member_card,
            0x18, 0x14, 0x20, 0x1C, 0x18, 0x14, 0x9A, 0x40);
    } else {
        D_8021B44C = func_00051eb0(0, 0, scenario_member_exchange_draw_member_card,
            0x120, 0x14, 0x128, 0x1C, 0xA6, 0x14, 0x128, 0x40);
    }
}

/* Close panel slot k and clear its stored pointer. */
static void func_001A2830(u8 k) {
    func_00052284(D_8021B448[k]);
    D_8021B448[k] = ((void *)0);
}

/*
 * Advance the exchange until it closes. Restore command group 5 and the current unit's mode.
 * Either site bit 0x100 or 0x200 adds one row to the base of 2. func_00131984 can override this
 * with row 1.
 */
void scenario_handle_site_member_exchange(void) {
    MapUnit *u = g_map_unit_ptrs[D_801F3658];
    s32 n;
    s32 loc;
    u16 f;
    if (scenario_update_site_member_exchange(D_8021B444)) {
        return;
    }
    D_801F0DE0 = 4;
    D_801F0FE1 = map_unit_get_command_menu_mode(u);
    D_801F0FDF = 5;
    n = 2;
    if (!(*(u32 *)u & 0x40)) {
        loc = u->location;
    } else {
        loc = g_map_unit_ptrs[D_801969BA[func_0012E968(u)][0]]->location;
    }
    f = g_stage_site_records[loc].flags;
    if (f & 0x100) {
        n++;
    } else if (f & 0x200) {
        n++;
    }
    if (func_00131984()) {
        n = 1;
    }
    D_801F0FE0 = n;
}

/* Return the effective site. Unit bit 0x40 redirects the lookup to the legion's first squad. */
static __inline__ int unit_site(MapUnit *unit)
{
    MapUnit *linked_unit;
    if (!(unit->flags & 0x40))
        return unit->location;
    linked_unit = g_map_unit_ptrs[D_801969BA[func_0012E968(unit)][0]];
    return linked_unit->location;
}

/*
 * Build the list for site in map pointer order and store it in D_8021B444. Both passes exclude
 * the current squad and require active and wakeable bits with bit 0x02 clear. Keep the tests
 * identical so the allocation covers every squad index and the final -1.
 */
void scenario_member_exchange_build_partner_list(s32 site)
{
    MapUnit *unit;
    s32 slot, count;
    for (count = slot = 0; slot < 30; slot++) {
        unit = g_map_unit_ptrs[slot];
        if ((unit->flags & 0x13) == 0x11 && unit->squad_index != D_801F3658)
            count += unit_site(unit) == site;
    }
    D_8021B444 = resource_alloc((count + 1) * sizeof(s32));
    for (count = slot = 0; slot < 30; slot++) {
        unit = g_map_unit_ptrs[slot];
        if ((unit->flags & 0x13) == 0x11 && unit->squad_index != D_801F3658 && unit_site(unit) == site)
            ((s32 *)D_8021B444)[count++] = unit->squad_index;
    }
    ((s32 *)D_8021B444)[count] = -1;
}

static u32 s_neighbor_padding[4] = { 0 };
