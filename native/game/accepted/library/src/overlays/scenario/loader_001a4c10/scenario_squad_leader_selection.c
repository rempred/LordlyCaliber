/*
 * Squad leader selection on the stage map. D_801971F2 indexes the member and position
 * arrays of each squad. Slot 0 holds the leader. D_80219621 maps the nine formation
 * cells back to member IDs, and D_801ED5B0 selects a cell.
 *
 * Change the squad lock and health rules in scenario_update_squad_leader_selection.
 * Check func_001A8C70 separately for legion anchors. The panel displays several values
 * that do not enter the decision, including level, alignment and item capacity.
 */

#include "common/bcopy.h"
#include "game/scenario_loader_1a4c10.h"
/* Keep the alternate header declarations separate. The code uses the shared character records. */
#define g_player_character_records scenario_item_characters
#include "game/scenario_item_views.h"
#undef g_player_character_records
#include "game/map_unit.h"
#include "game/dialog134.h"
#include "game/panel_constructor.h"
#include "game/ovl09_draw.h"
#include "game/scenario_loader_draw.h"
#include "game/class_field_lookups.h"
#include "game/character_record.h"
#include "game/unit_record_lookup.h"
#include "game/panel_rect_call.h"

static u8 D_80219620;
static u8 D_80219621[9];
static u8 D_8021962A;
static u8 D_8021962B;
static u8 D_8021962C;

u8 D_80219649;
Panel *D_80219650;
s32 D_80219654;
s32 D_80219658;

extern u8 D_80210219;
extern s32 D_801F3658;
extern s32 D_801ED5B0;
extern void *D_80214E80;
extern u8 D_80193BD8[];
extern u8 D_80193BF3[];
extern s32 D_801F3618;
extern u8 D_80213648[];

static const u32 D_802195DC = 0;
static const u8 D_802195E0[] = {
    0x81, 0x7C, 0x81, 0x7C, 0x81, 0x7C, 0x81, 0x7C,
    0x81, 0x7C, 0x81, 0x7C, 0x81, 0x7C, 0x81, 0x7C,
};

extern u16 g_player_soldier_hp_table[];
extern u8 D_80187C59[];
extern u8 D_80187C1A[];
static u32 s_leader_padding[2] = { 0 };
static u8 D_80219590 = 0;
static u32 s_leader_reserved[3] = { 0 };
u8 D_802195A0[8] = "";
extern s32 D_801F0DE0;
extern u8 D_801F0FDF;
extern u8 D_801F0FE0;
extern u8 D_801F0FE1;
extern u16 *D_800C4BDC;
extern u16 *D_800C4C4C;
extern u16 *D_801F0CA0;

void *resource_load_decompressed(u32 key);
void *resource_free(void *pointer);
void func_0010746C(void *unit);
s32 func_00147F1C(s32 id);
void func_0015DF10(u32 value);
void func_00052284(Panel *panel);
u8 class_get_leadership(s32 primary, s32 secondary);
void func_00147E94(s32 id);
u8 class_get_item_capacity(s32 primary, s32 secondary);
void stage_map_draw_element_icon(s32 x, s32 y, s32 element);
void stage_map_draw_alignment_gauge(s32 x, s32 y, u8 alignment);
void stage_map_draw_alignment_marker(s32 x, s32 y, u8 alignment);
void stage_map_draw_leadership_icon(s32 x, s32 y, u8 value);
void stage_map_draw_hp_pair(s32 x, s32 y, u16 hp, u16 max_hp);
void stage_map_draw_item_capacity_icon(s32 x, s32 y);
s32 map_unit_get_command_menu_mode(void *unit);

static void func_001A8318(void);
static s32 func_001A8C70(u8 primary, u8 secondary);

/* === Entry and exit === */

/*
 * Build the grid for D_801F3658, select the leader's cell and remember the leader's
 * initial condition for movement cleanup on exit.
 */
void scenario_init_squad_leader_selection(void)
{
    s32 slot;
    D_8021962B = 0;
    D_8021962C = 0;
    bzero(D_80219621, sizeof(D_80219621));
    /*
     * Five storage slots can occupy any of nine cells. A zero member leaves the cell
     * empty.
     */
    for (slot = 0; slot < SQUAD_MEMBER_SLOT_COUNT; slot++) {
        s32 member = D_801971F2[D_801F3658].members[slot];
        if (member) {
            D_80219621[D_801971F2[D_801F3658].positions[slot]] = member;
            if (slot == 0) {
                /*
                 * Zero HP takes priority. Only a leader with HP left sets the
                 * petrification snapshot.
                 */
                if (!g_player_character_records[member].record.hp)
                    D_8021962B = 1;
                else if (g_player_character_records[member].record.status_flags & CHARACTER_STATUS_PETRIFIED)
                    D_8021962C = 1;
            }
        }
    }
    D_80219650 = 0;
    D_80219654 = 0;
    D_80219658 = 0;
    D_80219649 = 0;
    D_8021962A = 0;
    D_801ED5B0 = D_801971F2[D_801F3658].positions[0];
    D_80214E80 = resource_load_decompressed(0x01DC2D10);
    /* Preserve the low nibble when switching the display to mode 0x20. */
    D_80210219 = (D_80210219 & 15) | 0x20;
}

/*
 * Release the panel resource. Reset movement if the current leader has HP after a zero
 * HP start or lacks the petrification bit recorded on entry. The two checks can refer
 * to different characters.
 */
static void func_001A7C2C(void)
{
    resource_free(D_80214E80);
    if (D_8021962B != 0 || D_8021962C != 0) {
        u8 leader = D_801971F2[D_801F3658].members[0];
        /*
         * D_80193BD8 and D_80193BF3 address HP and status at offsets 0x18 and 0x33 of
         * each 0x38 byte player row.
         */
        if ((D_8021962B != 0 && *(u16 *)(D_80193BD8 + leader * sizeof(CharacterRecord56)) != 0) ||
            (D_8021962C != 0 && !(D_80193BF3[leader * sizeof(CharacterRecord56)] & CHARACTER_STATUS_PETRIFIED))) {
            MapUnit *unit = g_map_unit_ptrs[D_801F3658];
            func_0010746C(unit);
            unit->flags &= ~MAP_UNIT_FLAG_HAS_DEST;
            unit->bytes_90[2] = 0;
            unit->bytes_90[1] = 0;
            unit->bytes_b8[0] = 0;
            unit->words_7c[2] = -1;
            unit->words_7c[1] = -1;
            /*
             * Use the unit's current position and map cell as its new destination and
             * home.
             */
            unit->dest_pos[0] = unit->pos[0];
            unit->dest_pos[1] = unit->pos[1];
            unit->dest_pos[2] = unit->pos[2];
            unit->home_tile = unit->map_cell;
            unit->flags &= ~0x02000000;
        }
    }
    D_80219658 = 0;
}

/* === Candidate checks and leader change === */

/*
 * Consume the request in D_80219658. Confirm either changes the leader immediately or
 * reports the failed check. Cancel starts closing the panel and leaves any earlier
 * change in place.
 */
void scenario_update_squad_leader_selection(void)
{
    /* Preserve the four unused words in the retail stack frame. */
    s32 frame_space[4];
    u8 member, primary, secondary;
    MapUnit *unit;
    func_001A8318();
    /*
     * Discard the request if the display entry word at flags has either bit in
     * 0x0C000000 set.
     */
    if (func_00147F1C((s32)g_map_unit_ptrs[D_801F3658])) {
        D_80219658 = 0;
        return;
    }
    if (D_80219658 == 0)
        return;
    /* Keep the rejection pending while the dialog returns 2. */
    if (D_80219649) {
        if (stage_map_update_message_dialog(D_80219620, 0, 0, 0, 1, 120) != 2) {
            D_80219649 = 0;
            D_80219658 = 0;
        }
    } else if (D_80219658 > 0) {
        member = D_80219621[D_801ED5B0];
        if (member != 0) {
            /*
             * The current leader's cell and an empty cell both give sound 9 without a
             * dialog.
             */
            if (D_801971F2[D_801F3658].positions[0] == D_801ED5B0) {
                D_80219658 = 0;
                func_0015DF10(9);
                return;
            }
            /*
             * Soldier IDs use class pair (1, 1). If the class passes, both success
             * paths still index the player record by member ID for health. The panel
             * uses a separate soldier HP table.
             */
            if (member >= PLAYER_CHARACTER_TABLE_COUNT) {
                primary = secondary = 1;
            } else {
                primary = g_player_character_records[member].record.primary_class_id;
                secondary = g_player_character_records[member].record.secondary_class_id;
            }
            unit = g_map_unit_ptrs[D_801F3658];
            /* Squad 0 rejects a replacement before either leadership test. */
            if (D_801F3658 == 0 && D_801971F2[0].positions[0] != D_801ED5B0) {
                D_80219620 = 0x4A;
                D_80219649 = 1;
                func_0015DF10(9);
            } else if (unit->flags & MAP_UNIT_FLAG_LEGION_ANCHOR) {
                /*
                 * An anchor needs leadership exactly 2, positive HP and a clear
                 * petrification bit.
                 */
                if ((u8)func_001A8C70(primary, secondary) && g_player_character_records[member].record.hp &&
                    !(g_player_character_records[member].record.status_flags & CHARACTER_STATUS_PETRIFIED)) {
                    scenario_change_squad_leader();
                    func_0015DF10(0);
                    D_80219658 = 0;
                    return;
                }
                /*
                 * Use 0x77 for an incapacitated regular character. Soldier IDs always
                 * take the class rejection message on failure.
                 */
                D_80219620 = member >= PLAYER_CHARACTER_TABLE_COUNT ||
                            (g_player_character_records[member].record.hp &&
                             !(g_player_character_records[member].record.status_flags & CHARACTER_STATUS_PETRIFIED))
                                ? 0x49 : 0x77;
                D_80219649 = 1;
                func_0015DF10(9);
            } else {
                /*
                 * Other squads accept any nonzero leadership with the same health
                 * checks. Their class rejection message is 0x48.
                 */
                if (class_get_leadership(primary, secondary) && g_player_character_records[member].record.hp &&
                    !(g_player_character_records[member].record.status_flags & CHARACTER_STATUS_PETRIFIED)) {
                    scenario_change_squad_leader();
                    func_0015DF10(0);
                    D_80219658 = 0;
                    return;
                }
                D_80219620 = member >= PLAYER_CHARACTER_TABLE_COUNT ||
                            (g_player_character_records[member].record.hp &&
                             !(g_player_character_records[member].record.status_flags & CHARACTER_STATUS_PETRIFIED))
                                ? 0x48 : 0x77;
                D_80219649 = 1;
                func_0015DF10(9);
            }
        } else {
            D_80219658 = 0;
            func_0015DF10(9);
        }
    } else {
        if (D_80219650)
            func_00052284(D_80219650);
        D_80210219 = 0x11;
        D_80219658 = -100;
        D_801F3618 = -1;
        func_0015DF10(1);
    }
}

/*
 * Promote the member under the cursor. Move the leader status bit and exchange both
 * slot entries with slot 0. Each member retains the same cell because the position
 * travels with the ID.
 */
void scenario_change_squad_leader(void)
{
    s32 slot;
    u8 saved;
    g_player_character_records[D_801971F2[D_801F3658].members[0]].record.status_flags &= ~CHARACTER_STATUS_SQUAD_LEADER;
    g_player_character_records[D_80219621[D_801ED5B0]].record.status_flags |= CHARACTER_STATUS_SQUAD_LEADER;
    /* The accepted candidate must occur in slots 1 through 4. */
    for (slot = 1; slot < SQUAD_MEMBER_SLOT_COUNT; slot++) {
        if (D_801971F2[D_801F3658].members[slot] == D_80219621[D_801ED5B0]) {
            saved = D_801971F2[D_801F3658].members[0];
            D_801971F2[D_801F3658].members[0] = D_801971F2[D_801F3658].members[slot];
            D_801971F2[D_801F3658].members[slot] = saved;
            saved = D_801971F2[D_801F3658].positions[0];
            D_801971F2[D_801F3658].positions[0] = D_801971F2[D_801F3658].positions[slot];
            D_801971F2[D_801F3658].positions[slot] = saved;
            break;
        }
    }
    /* Rebuild the cell lookup before setting bit 0x800 on the map display entry. */
    bzero(D_80219621, sizeof(D_80219621));
    for (slot = 0; slot < SQUAD_MEMBER_SLOT_COUNT; slot++) {
        u8 member = D_801971F2[D_801F3658].members[slot];
        if (member)
            D_80219621[D_801971F2[D_801F3658].positions[slot]] = member;
    }
    func_00147E94((s32)g_map_unit_ptrs[D_801F3658]);
}

/* === Candidate panel and class lookup === */

/* Create the candidate panel on the first update that needs it. */
static void func_001A8318(void)
{
    Panel **panel_slot = &D_80219650;
    if (*panel_slot == 0) {
        *panel_slot = func_00051eb0(0, 0, scenario_draw_squad_leader_candidate, 0x18, 0x18, 0x20, 0x20, 0x18, 0x18, 0x128, 0x3C);
    }
}

/*
 * Draw the hovered cell at the panel's page alpha. Vacancies get an empty panel and
 * soldiers get a placeholder name, a group count and pooled HP.
 */
void scenario_draw_squad_leader_candidate(Panel *panel, s32 page)
{
    s32 x, y, member, slot;
    s32 primary, secondary;
    u8 formation, slots[5];
    CharacterRecord56 *character;
    MapUnit *unit;
    if (!PANEL_ALPHA(panel, page))
        return;
    x = panel->field2C;
    y = panel->field30;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000523b4(PANEL_ALPHA(panel, page));
    member = D_80219621[D_801ED5B0];
    /*
     * For soldiers the shared display fields come from row 0 and the class queries use
     * (1, 1).
     */
    if (member >= PLAYER_CHARACTER_TABLE_COUNT) {
        secondary = 1;
        primary = 1;
        character = &g_player_character_records[0];
    } else {
        character = &g_player_character_records[member];
        primary = character->record.primary_class_id;
        secondary = character->record.secondary_class_id;
    }
    if (!member) {
        stage_map_draw_element_icon(x + 14, y + 18, 0);
        stage_map_load_digit_sheet();
        stage_map_draw_icon(x + 2, y + 5, 0);
        stage_map_draw_icon(x + 88, y + 5, 1);
        stage_map_draw_icon(x + 124, y + 5, 3);
        stage_map_draw_icon(x + 198, y + 5, 2);
        stage_map_draw_icon(x + 240, y + 5, 7);
        stage_map_draw_movement_type(255, x + 237, y + 20);
        stage_map_draw_item_capacity_icon(x + 168, y + 4);
        DRAW_EMPTY_PANEL(panel, page, x + 64, y);
        return;
    }
    /* The secondary class controls whether the gauge and leadership icon are drawn. */
    if (secondary != 1) {
        stage_map_draw_alignment_gauge(x + 32, y + 18, character->record.alignment);
        stage_map_draw_leadership_icon(x + 2, y + 17, class_get_leadership(primary, secondary));
    }
    stage_map_draw_element_icon(x + 14, y + 18, character->record.element);
    stage_map_load_icon_texture(D_801F36C0 + 0x420, D_801F0B90 + 0x39C8, 64, 16, 2);
    unit = g_map_unit_ptrs[D_801F3658];
    stage_map_draw_icon(x + 63, y + 1, 0x17);
    stage_map_load_digit_sheet();
    if (member < PLAYER_CHARACTER_TABLE_COUNT) {
        stage_map_draw_alignment_marker(x + 32, y + 18, character->record.alignment);
        stage_map_draw_icon(x + 2, y + 5, 0);
        stage_map_draw_icon(x + 88, y + 5, 1);
        stage_map_draw_icon(x + 124, y + 5, 3);
        stage_map_draw_hp_pair(x + 198, y + 5, character->record.hp, character->record.max_hp);
        stage_map_draw_signed_digits(x + 19, y + 5, character->field_34, 2);
        stage_map_draw_signed_digits(x + 103, y + 5, character->record.level, 0);
        stage_map_draw_signed_digits(x + 143, y + 5, character->experience, 0);
        stage_map_draw_signed_digits(x + 178, y + 5, class_get_item_capacity(primary, secondary), 1);
    } else {
        stage_map_draw_signed_digits(x + 8, y + 5, stage_map_count_soldier_hp_groups(member), 1);
        stage_map_draw_icon(x + 19, y + 5, 7);
        stage_map_draw_signed_digits(x + 31, y + 5, 3, 1);
        stage_map_draw_signed_digits(x + 178, y + 5, 1, 1);
        stage_map_draw_hp_pair(x + 198, y + 5, g_player_soldier_hp_table[member], D_80190F82.pool.maximum);
    }
    stage_map_draw_movement_type(class_get_movement_type(primary, secondary) - 1, x + 237, y + 20);
    stage_map_draw_item_capacity_icon(x + 168, y + 4);
    /*
     * The follower flag controls the formation marker. The stricter leadership test
     * above uses the anchor flag.
     */
    if (unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) {
        s32 position;
        formation = func_0012E968(unit);
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80213648);
        stage_map_load_icon_texture(D_801F36C0 + 0x360, D_801F0B90 + ((g_legion_records[formation].formation << 7) + 0x11C8), 16, 16, 2);
        stage_map_draw_icon(x + 42, y + 1, 0x21);
        stage_map_load_icon_texture(D_801F36C0 + 0x1A0, D_801F0B90 + 0x1648, 16, 4, 2);
        func_0012AE10(slots, (u8 *)&g_legion_records[formation], g_legion_records[formation].formation);
        for (slot = 0; slot < SQUAD_MEMBER_SLOT_COUNT; slot++)
            if (slots[slot] == D_801F3658)
                break;
        /*
         * Look up the squad in formation order. The high nibble gives the column in
         * three pixel steps and the low nibble gives the row.
         */
        position = D_8021021C[g_legion_records[formation].formation - 1][slot];
        {
            s32 column = (position >> 4) * 3 + 42;
            s32 row = (position & 15) + 1;
            stage_map_draw_icon(x + column, y + row, 0x36);
        }
    }
    if (member >= PLAYER_CHARACTER_TABLE_COUNT) {
        func_0004ef34((void *)D_802195E0, x + 54, y + 18);
        func_0004ef34((void *)class_get_name(primary, secondary), x + 148, y + 18);
    } else {
        func_0004ef34(character, x + 54, y + 18);
        func_0004ef34((void *)class_get_name(primary, secondary), x + 148, y + 18);
    }
}

/*
 * Return 1 for leadership 2 in the resolved class. In each 0x48 byte class row,
 * D_80187C59 reads related_class_id at +0x45 and D_80187C1A reads leadership at +6. Use
 * the primary row only when it names the supplied secondary class.
 */
static s32 func_001A8C70(u8 primary, u8 secondary)
{
    if (D_80187C59[primary * sizeof(CharacterClassRecord)] != secondary) {
        return D_80187C1A[secondary * sizeof(CharacterClassRecord)] == 2;
    }
    return D_80187C1A[primary * sizeof(CharacterClassRecord)] == 2;
}

/* === Formation input === */

/*
 * Handle help, movement and button requests for the selected cell. A pending close
 * waits until the incremented counter reaches 11, then cleans up and restores map
 * command state 4.
 */
void scenario_handle_squad_leader_input(void)
{
    s32 selection;
    s32 previous;
    if (D_80219658 == -100) {
        if (++D_80219590 >= 11) {
            func_001A7C2C();
            D_801F0FE1 = map_unit_get_command_menu_mode(g_map_unit_ptrs[(D_801F0DE0 = 4, D_801F3658)]);
            D_801F0FDF = 2;
            D_801F0FE0 = 3;
        }
        return;
    }
    if ((*D_800C4BDC & D_801F0CA0[3]) && func_0005526c(0x300) == 0) {
        func_00054e24(0x31051, 0x200, 0x98, 0x70, 0xA8, 0x80, 0x18, 0x64, 0x128, 0x8C);
        func_0015DF10(0x10);
        return;
    }
    /*
     * An open help panel pauses the editor. A rejection message suppresses only
     * movement below.
     */
    if (func_0005526c(0x300) != 0) {
        return;
    }
    selection = D_801ED5B0;
    previous = selection;
    if (D_80219649 == 0) {
        /* Move by one row within cells 0 through 8. */
        if (*D_800C4C4C & 0x800) {
            if (selection >= 3) {
                selection -= 3;
            }
        } else if (*D_800C4C4C & 0x400) {
            if (selection < 6) {
                selection += 3;
            }
        }
        /*
         * Check the second axis independently, so one update can also move within the
         * resulting row. Mask 0x200 increases the cell and 0x100 decreases it.
         */
        if (*D_800C4C4C & 0x200) {
            if (selection < 3) {
                selection += selection < 2;
            } else if (selection < 6) {
                selection += selection < 5;
            } else {
                selection += selection < 8;
            }
        } else if (*D_800C4C4C & 0x100) {
            if (selection < 3) {
                selection -= selection > 0;
            } else if (selection < 6) {
                selection -= selection >= 4;
            } else {
                selection -= selection >= 7;
            }
        }
        if (selection != previous) {
            func_0015DF10(2);
        }
    }
    D_801ED5B0 = selection;
    if (*D_800C4BDC & D_801F0CA0[0]) {
        D_80219658 = 1;
    } else if (*D_800C4BDC & D_801F0CA0[1]) {
        D_80219658 = -1;
    }
    scenario_update_squad_leader_selection();
}

static const u32 s_leader_tail[4] = { 0 };
