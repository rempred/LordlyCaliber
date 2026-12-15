/*
 * Stage map command groups and legion formation selection.
 * D_80213670 points to the active MenuState. A MenuEntry uses end as its absolute row index,
 * with negative one marking the terminator. The cursor position counts only rows in its
 * group. Keep the row indices, next and previous links and the five saved positions
 * consistent when changing a menu.
 *
 * D_80214EB9 reports the selected row. Test for 0xFF cancellation before testing bit 0x80 for
 * a pending result. With returning clear, D_80214EB8 also reports the position within the
 * group. Formation handlers use that position plus one.
 */
#include "game/army_records.h"
#include "game/cold_boot_loader_panels.h"
#include "game/display_list_cursor.h"
#include "game/map_unit.h"
#include "game/ovl04_window_records.h"
#include "game/ovl09_menu.h"
#include "game/panel_constructor.h"
#include "game/scenario_loader_draw.h"
#include "game/texture_load_calls.h"
#include "game/unit_record_lookup.h"

static s32 *D_80214E60;

extern u8 D_80214EB8;
extern u8 D_80214EB9;
extern Scene D_800E7A30;
extern u8 D_800E7A33;
extern s16 D_800E91D0;
extern s32 *D_800E9230;
extern u8 D_800E9238;
extern u8 D_800E9236;
extern u8 D_800E9248;
extern s32 D_801F3658;
extern u8 D_800E7A32[];
extern u16 *D_800C4BDC;
extern u16 *D_800C4C4C;
extern void *D_80214F5C;
extern u8 D_800E9C0E;

int func_0000735C(unsigned short, void *, short, short, short, short, unsigned short);
void func_0015DF10(u32);
s32 func_0005c110(s32);
s32 func_0005c140(s32);
void func_0005c184(s32);
void func_0005c190(void);
void func_0004ef18(void);
void *resource_load_decompressed(u32 handle);
void *resource_free(void *p);
void func_0004cb6c(s32, s32, s32, s32, s32, s32, s32);

static void func_00155CC8(void);
static void func_00155CF0(void);
static void func_0015638C(s32 x, s32 spacing, s16 alpha, u8 count, u8 position, u8 group, u8 selected, u8 returning,
                   u8 draw);

/* Refresh both the input row and the row used to draw the label after a position change. */
#define STATE D_80213670
#define REFRESH() { \
    STATE->count = stage_map_count_command_group_entries(STATE->entries, STATE->group); \
    STATE->current = stage_map_get_command_group_selection(STATE->entries, STATE->group); \
    STATE->last = STATE->current; \
}

/* The menu reads these two halfwords from MenuEntry.pad18. */
typedef struct {
    u8 reserved_18[6];
    u16 field_1E, field_20;
} MenuImageFields;

#define MENU_IMAGE(entry) ((const MenuImageFields *)(entry)->pad18)

/* === Menu setup and initial selection === */
/*
 * Schedule the table at selection with initial as a group position and parameter as the
 * group. A nonzero mode seeds the pending row from the first table word. Mode zero seeds both
 * result bytes from the position.
 */
void stage_map_open_command_menu(u8 mode, s32 *selection, u8 initial, u8 parameter) {
    s32 slot;
    D_80214E60 = selection;
    if (mode) {
        D_80214EB9 = *selection | 0x80;
    } else {
        D_80214EB8 = initial;
        /*
         * Values above seven fall back to pending zero here. The scene slot still gets
         * initial unchanged.
         */
        if (initial < 8) {
            D_80214EB8 = initial | 0x80;
        } else {
            D_80214EB8 = 0x80;
        }
        D_80214EB9 = D_80214EB8;
    }
    slot = func_0000735C(0xC000, stage_map_init_command_menu, 0x58, 0x78, 0x62, 0x82, 0xC8);
    g_state_slot_records[slot].unk88 = initial;
    g_state_slot_records[slot].unk89 = parameter;
    g_state_slot_records[slot].unk8A = mode;
}

/*
 * Install the scene callbacks for slot, resolve the initial row and clear all five saved
 * positions. The first update creates the panel.
 */
void stage_map_init_command_menu(s32 slot)
{
    MenuState *state;
    MenuEntry **entries;

    D_800E7A30.flags2 |= 8;
    D_800E7A33 |= 1;
    D_800E7A30.flags2 |= 1;
    D_800E7A30.flags |= 0x200;
    D_800E7A30.update = stage_map_update_command_menu;
    D_800E7A30.draw = stage_map_finish_command_menu_draw;
    D_800E7A30.size = 0x7C;
    D_800E7A30.data = 0;
    D_800E91D0 = slot;
    /*
     * Relative to D_800E91D0 these writes set entries at +0x60, position at +0x68, group at
     * +0x66 and returning at +0x78.
     */
    D_800E9230 = D_80214E60;
    D_800E9238 = D_800E7A30.unk88;
    D_800E9236 = D_800E7A30.unk89;
    D_800E9248 = D_800E7A30.unk8A;
    state = D_80213670;
    entries = &state->entries;
    D_80213670->count = stage_map_count_command_group_entries(*entries, state->group);
    D_80213670->current = stage_map_get_command_group_selection(D_80213670->entries, D_80213670->group);
    D_80213670->saved[0] = 0;
    D_80213670->saved[1] = 0;
    D_80213670->saved[2] = 0;
    D_80213670->saved[3] = 0;
    D_80213670->saved[4] = 0;
    D_80213670->previous = 255;
    D_80213670->last = D_80213670->current;
    D_80213670->parent = 0;
    D_80213670->step = 0;
    {
        MenuState *first_state = D_80213670;
        MenuState *last_state;
        first_state->reverse = 0;
        last_state = D_80213670;
        first_state->transition = 255;
        first_state->opacity = 0;
        last_state->panel = 0;
        last_state->phase = 0;
    }
}

/* === Input and transitions === */
/* Raise the opening opacity by 64, saturating at 255. */
static __inline__ s16 raise_opacity(s16 current)
{
    if (current + 64 < 256) return current + 64;
    return 255;
}

/* Lower the closing opacity by 64, stopping at zero. */
static __inline__ s16 lower_opacity(s16 current)
{
    if (current - 64 >= 0) return current - 64;
    return 0;
}

/*
 * Advance one scene update. Phases 0 and 2 fade in and out, 1 handles input, 3 publishes the
 * result and 4 changes groups. Confirm checks the current row even when the caller already
 * filtered the command table.
 */
void stage_map_update_command_menu(s32 slot)
{
    MenuEntry *entry = &STATE->entries[STATE->current];
    s16 value;
    MenuState *fade_state;
    switch (STATE->phase) {
    case 0:
        if (!STATE->step) {
            func_00155CC8();
            STATE->panel = panel_create(4, 0, stage_map_draw_command_menu, 16, 94, 304, 178);
            STATE->panel->flags |= 3;
            STATE->step++;
            STATE->opacity += 64;
        } else if (STATE->step == 4) {
            STATE->phase = 1;
        } else {
            STATE->step++;
            fade_state = STATE;
            value = raise_opacity(fade_state->opacity);
            fade_state->opacity = value;
        }
        return;
    case 1:
        if ((*D_800C4BDC & 0x1000) && !func_0005526c(0x300)) {
            u16 key;
            u8 low = entry->key;
            /*
             * For these two low bytes, stage flag 0x11 rewrites the key in the table itself.
             */
            if ((low == 0x4C) | (low == 0x5A)) {
                if (func_0005c110(17)) entry->key = 0x105A;
                else entry->key = 0x104C;
            }
            key = entry->key;
            /*
             * A selected unit with bit 0x40 changes only this help request from 0x1040 to
             * 0x1041.
             */
            if (D_801F3658 != -1 && (((g_map_unit_ptrs[D_801F3658]->flags >> 6) & 1) & (key == 0x1040))) key++;
            func_00054e24(key | 0x30000, 0x200, 152, 32, 168, 48, 24, 20, 296, 60);
            func_0005526c(0x300)->content->field5F4 = 2;
            func_0015DF10(16);
            return;
        }
        /*
         * An open help panel blocks command input, including cancel and horizontal repeats.
         */
        if (func_0005526c(0x300)) return;
        break;
    case 2:
        if (!STATE->step) {
            STATE->step++;
            STATE->opacity -= 64;
        } else if (STATE->step == 4) {
            STATE->phase = 3;
        } else {
            STATE->step++;
            fade_state = STATE;
            value = lower_opacity(fade_state->opacity);
            fade_state->opacity = value;
        }
        return;
    case 3:
        /* Publish the final row after fading. Grouped menus leave the position byte alone. */
        if (STATE->returning) D_80214EB9 = STATE->current;
        else {
            D_80214EB9 = STATE->current;
            D_80214EB8 = STATE->position;
        }
        panel_destroy(STATE->panel);
        func_00155CF0();
        D_800E7A32[0] |= 2;
        return;
    case 4:
        /* Commit the group change only after the outgoing alpha crosses below zero. */
        STATE->transition -= 64;
        if (STATE->transition < 0) {
            STATE->transition = 255;
            if (!STATE->reverse) {
                STATE->previous = STATE->group;
                STATE->group = entry->next;
                /* A group number doubles as an index into saved[5]. */
                STATE->saved[STATE->previous] = STATE->position;
                if (entry->next == 4) {
                    /*
                     * Group 4 starts on the legion formation. The lookup must find a legion
                     * and its one based formation must map to an existing position.
                     */
                    STATE->parent = g_legion_records[func_0012E968(g_map_unit_ptrs[D_801F3658])].formation - 1;
                    STATE->position = STATE->parent;
                    STATE->returning = 0;
                    /*
                     * Keep the original position tagged for backtracking while the cursor
                     * moves independently.
                     */
                    STATE->parent |= 0x80;
                } else {
                    STATE->position = STATE->saved[STATE->group];
                }
            } else {
                MenuEntry *cursor;
                s32 matching = -1;
                STATE->previous = STATE->group;
                STATE->group = entry->previous;
                STATE->saved[STATE->previous] = STATE->position;
                {
                    MenuEntry *start = STATE->entries;
                    MenuEntry *current = (MenuEntry *)(STATE->current * sizeof(MenuEntry) + (u32)start);
                    s32 desired_group = current->previous;
                    s32 desired_next = current->group;
                    /*
                     * Count parent rows from zero. The first next link to the departing group
                     * ends the scan regardless of its group. No terminator check protects a
                     * missing link.
                     */
                    cursor = start;
                scan_entries:
                    matching += cursor->group == desired_group;
                    if (desired_next == cursor->next) goto found_entry;
                    cursor++;
                    goto scan_entries;
                found_entry:
                    ;
                }
                STATE->position = matching;
                STATE->returning = 1;
            }
            REFRESH();
            STATE->phase = 1;
            STATE->step = 0;
        }
        return;
    }
    /*
     * Publish the flag at 0x80196F58. A flag of negative one always passes. Otherwise
     * func_0005c140 admits only a clear bit in D_80197AE7.
     */
    func_0005c184(entry->flag);
    if (*D_800C4BDC & 0x8000) {
        STATE->step = 0;
        func_0015DF10(6);
        /*
         * An admitted link starts a transition. An admitted leaf closes with the low seven
         * row bits.
         */
        if (entry->next != -1) {
            if (func_0005c140(entry->flag)) {
                STATE->reverse = 0;
                STATE->phase = 4;
            } else {
                /*
                 * A disabled row sets bit 0 of D_801951A1 and requests sound 9, leaving the
                 * menu open.
                 */
                func_0005c190();
                func_0015DF10(9);
            }
        } else if (func_0005c140(entry->flag)) {
            STATE->current &= 127;
            STATE->phase = 2;
            return;
        } else {
            func_0005c190();
            func_0015DF10(9);
        }
    } else if (*D_800C4BDC & 0x4000) {
        STATE->step = 0;
        func_0015DF10(1);
        if (entry->previous != -1) {
            /*
             * Back from the formation group restores the original ordinal before the reverse
             * transition.
             */
            if (STATE->parent & 0x80) {
                STATE->parent &= 127;
                D_80214EB8 = STATE->parent;
            }
            STATE->reverse = 255;
            STATE->phase = 4;
        } else {
            /* Back without a parent publishes 0xFF after the closing fade. */
            STATE->current = 255;
            STATE->phase = 2;
            return;
        }
    } else {
        /*
         * Horizontal repeats wrap within this group, even when its rows are interleaved in
         * the table.
         */
        if (*D_800C4C4C & 0x100) {
            if (STATE->position >= STATE->count - 1) STATE->position = 0;
            else STATE->position++;
            func_0015DF10(2);
        } else if (*D_800C4C4C & 0x200) {
            STATE->position = STATE->position == 0 ? STATE->count - 1 : STATE->position - 1;
            func_0015DF10(2);
        }
        /*
         * The pending row still reflects the old position here. REFRESH resolves the new row
         * below.
         */
        if (STATE->returning) D_80214EB9 = STATE->current | 128;
        else {
            D_80214EB9 = STATE->current | 128;
            D_80214EB8 = STATE->position | 128;
        }
    }
    REFRESH();
}

/* === Scene and resource callbacks === */
/* Run the scene draw cleanup and clear D_8018F480. */
void stage_map_finish_command_menu_draw(s32 slot) {
    func_0004ef18();
    D_8018F480 = 0;
}

/* Load the image behind the selected label when the menu opens. */
static void func_00155CC8(void) {
    D_80214F5C = resource_load_decompressed(0x1DF98EA);
}

/* Release the selection background after the closing fade. */
static void func_00155CF0(void) {
    resource_free(D_80214F5C);
}

/* === Group indexing === */
/*
 * Count matching rows through the terminator. Its group is tested too, so keep it outside the
 * visible groups.
 */
u8 stage_map_count_command_group_entries(MenuEntry *rows, u8 group) {
    u8 count = 0;
    u8 i = 0;
    MenuEntry *entry;
    do {
        entry = &rows[i];
        if (entry->group == group) {
            count++;
        }
        i++;
    } while (entry->end != -1);
    return count;
}

/*
 * Translate the current group ordinal to the low byte of the matching row index. This scan
 * has no end test. Every reachable position needs a matching entry.
 */
u8 stage_map_get_command_group_selection(MenuEntry *rows, u8 group) {
    s8 position = -1;
    u32 i = 0;
    MenuEntry *entry;
    do {
        entry = &rows[(u8)i];
        if (entry->group == group) {
            position++;
        }
        i++;
    } while (position != (s8)D_80213670->position);
    return (u8)entry->end;
}

/*
 * Count the incoming group for drawing, including a matching terminator just as in the
 * update.
 */
static inline u8 count_in_group(MenuEntry *rows, u8 group) {
    u8 count = 0;
    u8 index = 0;
    MenuEntry *entry;

    do {
        entry = &rows[index];
        if (entry->group == group) {
            count++;
        }
        index++;
    } while (entry->end != -1);
    return count;
}

/* Scale the horizontal displacement by the transition fraction with integer division. */
static inline s32 menu_center(s32 middle, s32 delta, s32 spread) {
    return middle - (delta * spread) / 255;
}

/* === Command strip layout === */
/*
 * Draw the current group and, during a transition, the destination group with complementary
 * alpha. Both strips use the same interpolated x origin with separate spacing calculations.
 */
void stage_map_draw_command_menu(Panel *panel, s32 slot) {
    MenuState *menu;
    MenuEntry *entry = 0;
    u8 new_count, group, enabled, draw;
    u16 opacity;
    s32 x, spacing;
    /* The saved-register offsets leave this gap in the KMC frame. */
    u8 unused_frame[16];

    if (!PANEL_ALPHA(panel, slot)) {
        return;
    }

    draw = 0;
    enabled = 0;
    group = 0;
    menu = D_80213670;
    new_count = 0;

    if (menu->transition < 255) {
        s32 phase;
        u8 old_count;

        entry = &menu->entries[menu->current];
        if (!menu->reverse) {
            group = entry->next;
            /*
             * A forward transition into group 4 uses the formation images for the incoming
             * strip.
             */
            enabled = entry->next != 4;
        } else {
            group = entry->previous;
            enabled = 1;
        }
        new_count = count_in_group(D_80213670->entries, group);
        if (entry->next > 0) {
            draw = 1;
        }

        opacity = (u16)D_80213670->transition;
        phase = D_80213670->transition;
        old_count = D_80213670->count;
        x = menu_center(((320 - new_count * 18) >> 1), old_count - new_count, phase * 9);
        /*
         * Expanding from a single row would divide by zero here. Shrinking to one has the
         * same issue in the incoming pass.
         */
        if (old_count < new_count) {
            spacing = ((float)(new_count - old_count) / (float)(old_count - 1) * 18.0f) *
                      (255 - phase) / 255.0f + 18.0f;
        } else {
            s32 min_spacing = (new_count - 1) * 18 / old_count;

            spacing = (18 - min_spacing) * phase / 255 + min_spacing;
        }
    } else {
        s32 count, phase, half_width;

        opacity = (u16)menu->opacity;
        phase = menu->opacity;
        count = menu->count - 1;
        half_width = phase * 9;
        /* At full opacity the first x is 151 minus nine pixels for each additional cell. */
        x = 151 - (count * half_width) / 255;
        spacing = (half_width * 2) / 255;
    }

    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_000523b4((s16)opacity);
    D_8018F480 = 0;
    func_0015638C(x, spacing, opacity, D_80213670->count, D_80213670->position, D_80213670->group,
                  D_80213670->last, D_80213670->returning, draw);

    if (D_80213670->transition != 255) {
        MenuState *current = D_80213670;
        s8 selected;
        s8 ordinal;
        u8 current_count;
        u8 entry_index;
        s32 phase, half_width, delta, middle;
        s32 next_count, shift;
        s16 incoming_alpha;
        MenuEntry *cursor;

        /* KMC uses loop depth to weight the selected position and entry index. */
        do {
            /*
             * Preview the same initial formation position that phase 4 will install on entry.
             */
            if (!current->reverse && entry->next == 4) {
                do {
                    selected = g_legion_records[func_0012E968(g_map_unit_ptrs[D_801F3658])].formation - 1;
                } while (0);
                break;
            }
            selected = current->saved[group];
        } while (0);

        /* Resolve the incoming label by group ordinal before the active group changes. */
        ordinal = -1;
        cursor = D_80213670->entries;
        do {
            entry = cursor;
            if (entry->group == group) {
                ordinal++;
            }
            cursor = entry + 1;
        } while (ordinal != selected);
        do {
            entry_index = (u8)entry->end;
        } while (0);

        current_count = D_80213670->count;
        next_count = new_count;
        phase = (s16)opacity;
        delta = current_count - next_count;
        half_width = phase * 9;
        middle = (320 - next_count * 18) >> 1;
        shift = delta * half_width / 255;

        /* Both one-trip scopes keep the center in v1 and the phase product in a0. */
        do {
            do {
                x = middle - shift;
            } while (0);
        } while (0);

        if (current_count < new_count) {
            s32 min_spacing = (current_count - 1) * 18 / next_count;

            spacing = (18 - min_spacing) * (255 - phase) / 255 + min_spacing;
        } else {
            spacing = ((float)delta / (float)(next_count - 1) * 18.0f) * phase / 255.0f + 18.0f;
        }

        incoming_alpha = (s16)(255 - (u16)D_80213670->transition);

        COMBAT_DRAW_PAIR(0xE7000000, 0);
        func_000523b4(incoming_alpha);
        func_0015638C(x, spacing, incoming_alpha, new_count, selected, group, entry_index, enabled, 1);
    }
}

/* Draw one strip. The returning byte selects grouped command art or the formation sheet. */
static void func_0015638C(s32 x, s32 spacing, s16 alpha, u8 count, u8 position, u8 group, u8 selected, u8 returning,
                   u8 draw) {
    s32 texture_x, texture_y;
    u32 strip_rect;
    s32 background_offset;
    u32 left_word;
    s32 clip_mask;
    s32 top;
    u32 mode_word;
    MenuEntry *entry;
    s32 background_right;
    s32 texture_offset;
    s32 bank;
    /* Share the mode prefix, signed quarter-pixel X and image index to keep KMC allocation. */
    s32 texture_work;
    s32 entry_x;
    s32 visible_index;
    u32 entry_index;
    u32 origin_word;
    u32 strip_width;
    u32 resource;
    CombatDrawCommand *setup_commands;
    CombatDrawCommand *origin_command;
    CombatDrawCommand *sync_commands;
    CombatDrawCommand *strip_commands;
    CombatDrawCommand *icon_commands;
    CombatDrawCommand *color_command;

    /* Both callers pass a ninth byte, unused here. */
    (void)draw;

    /* The background and the label both require full opacity and a nonzero D_800E9C0E. */
    if (alpha == 255) {
        /* KMC folds this repeated assignment and keeps the mode prefix in the delay slot. */
        texture_work = (s32)0xE3000000U;
        if (x < 0) {
            texture_work = (s32)0xE3000000U;
        }
        if (D_800E9C0E != 0) {
            /* Keep the top between the two halves of the mode word. */
            do {
                top = 135;
            } while (0);
            mode_word = texture_work | 0x1001;
            setup_commands = g_display_list_cursor;
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFFC0);
            COMBAT_DRAW_PAIR(mode_word, 0);
            COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
            COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
            COMBAT_DRAW_PAIR(0xD7000002, 0x80008000);
            COMBAT_DRAW_PAIR(0xFD180000, (u32)D_80214F5C);
            COMBAT_DRAW_PAIR(0xF5180000, 0x07054150);
            COMBAT_DRAW_PAIR(0xE6000000, 0);
            COMBAT_DRAW_PAIR(0xF3000000, 0x073FF080);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xF5181000, 0x54150);
            COMBAT_DRAW_PAIR(0xF2000000, 0x7C07C);
            COMBAT_DRAW_PAIR(0xE7000000, 0);

            origin_command = setup_commands + 15;
            gTitleCardDisplayListCursor = origin_command;
            gTitleCardDisplayListCursor = setup_commands + 16;
            origin_command->first = 0xE1000000;
            /* Center a 64 pixel background over the selected 18 pixel cell. */
            background_offset = position * spacing - 23;
            entry_x = x + background_offset;
            background_right = entry_x + 0x40;
            setup_commands[14].first =
                ((((background_right * 4) & (~(s16)(background_right * 4) >> 31) & 0xFFC) << 12) |
                 0xE400029C);
            /* The one-trip scope keeps the right corner ahead of the left clip. */
            do {
                left_word = entry_x * 4;
                texture_work = (s16)left_word;
                clip_mask = ~texture_work >> 31;
                left_word &= clip_mask;
                left_word &= 0xFFC;
                left_word <<= 12;
                setup_commands[14].second = left_word | 0x21C;
            } while (0);
            if (texture_work < 0) {
                texture_offset = texture_work * 8;
                origin_word = (0U - (texture_offset & -(texture_offset <= 0))) << 16;
            } else {
                origin_word = 0;
            }
            origin_command->second = origin_word;
            if (top * 4 < 0) {
                /* The fixed top needs no adjustment. Retail retains the second store. */
                origin_command->second = origin_word;
            }
            COMBAT_DRAW_PAIR(0xF1000000, 0x04000800);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
            COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
            COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A4000);
            COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
            COMBAT_DRAW_PAIR(0xE7000000, 0);
        }
    }

    func_000523b4(alpha);
    color_command = gTitleCardDisplayListCursor;
    entry_x = x;
    gTitleCardDisplayListCursor = color_command + 1;
    color_command[0].first = 0xFA000000;
    color_command[0].second = 0x50505000U | (u8)alpha;

    /* Entry indices scan the table. Only visible columns advance X. */
    entry_index = 0;
    visible_index = 0;
    /* KMC places the first comparison spill before the loop invariants with this guard. */
    if (visible_index < count) {
        top = 120;
        for (; visible_index < count; entry_index++) {
            if (returning != 0) {
                entry = &D_80213670->entries[(u8)entry_index];
                if (entry->group != group) {
                    continue;
                }
                resource = 0x0218E9B4;
                bank = 1;
                texture_work = 0;
            } else {
                resource = 0x02093576;
                bank = 2;
                texture_work = 9;
            }
            func_000E4BE0(resource, bank, texture_work);
            if (position != visible_index || alpha != 255) {
                func_0004cb6c(entry_x, top, entry_x + 17, top + 20, 0, 0, 0);
            } else if (position == visible_index && alpha == 255) {
                COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00U | (u8)alpha);
                func_0004cb6c(entry_x, top, entry_x + 17, top + 20, 0, 0, 0);
                COMBAT_DRAW_PAIR(0xFA000000, 0x50505000U | (u8)alpha);
            }
            visible_index += 1;
            entry_x += spacing;
        }
    }

    sync_commands = gTitleCardDisplayListCursor;
    gTitleCardDisplayListCursor = sync_commands + 1;
    sync_commands[0].first = 0xE7000000;
    sync_commands[0].second = 0;

    /* Retail keeps both selection and opacity tests inside the opaque underline pass. */
    if (alpha == 255) {
        entry_x = x;
        gTitleCardDisplayListCursor = sync_commands + 2;
        sync_commands[1].first = 0xFA000000;
        sync_commands[1].second = 0x50505000U | (u8)alpha;
        visible_index = 0;
        for (entry_index = 0; visible_index < count; entry_index++) {
            if (returning != 0) {
                entry = &D_80213670->entries[(u8)entry_index];
                if (entry->group != group) {
                    continue;
                }
                /*
                 * The extra mark requires a positive next link and excludes flag 0x26. It
                 * ignores the disable bit.
                 */
                if (entry->next > 0 && entry->flag != 0x26) {
                    func_000E4BE0(0x0218E9B4U, 1, 1);
                    if (position != visible_index || alpha != 255) {
                        func_0004cb6c(entry_x, 117, entry_x + 17, 120, 0, 0, 0);
                    } else if (position == visible_index && alpha == 255) {
                        COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00U | (u8)alpha);
                        func_0004cb6c(entry_x, 117, entry_x + 17, 120, 0, 0, 0);
                        COMBAT_DRAW_PAIR(0xFA000000, 0x50505000U | (u8)alpha);
                    }
                }
            }
            visible_index += 1;
            entry_x += spacing;
        }
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }

    entry_x = x + 1;
    top = 122;
    texture_x = 0;
    texture_y = 0;
    visible_index = 0;
    for (entry_index = 0; visible_index < count; entry_index++) {
        if (returning != 0) {
            entry = &D_80213670->entries[(u8)entry_index];
            if (entry->group != group) {
                continue;
            }
            /*
             * Grouped icons use a 16 pixel strip index from the halfword at entry offset
             * 0x1E.
             */
            func_000E4FE4(0x0218E9B4U, 1, 2, (u16)(MENU_IMAGE(entry)->field_1E >> 4), 16);
        } else {
            func_000E4BE0(0x02093576U, 2, 10);
        }
        icon_commands = gTitleCardDisplayListCursor;
        icon_commands[0].first = 0xE7000000;
        icon_commands[0].second = 0;
        gTitleCardDisplayListCursor = icon_commands + 1;
        if (position == visible_index && alpha == 255) {
            func_000523b4(alpha);
            if (returning) {
                func_0004cb6c(entry_x, top, entry_x + 15, top + 15, 0, 0, 0);
            } else {
                func_0004cb6c(entry_x, top, entry_x + 15, top + 15, texture_x, texture_y, 0);
            }
        } else {
            gTitleCardDisplayListCursor = icon_commands + 2;
            icon_commands[1].first = 0xFA000000;
            icon_commands[1].second = 0x50505000U | (u8)alpha;
            if (returning) {
                func_0004cb6c(entry_x, top, entry_x + 15, top + 15, 0, 0, 0);
            } else {
                func_0004cb6c(entry_x, top, entry_x + 15, top + 15, texture_x, texture_y, 0);
            }
        }
        /* Keep the sync ahead of the coordinate updates in KMC. */
        do {
            icon_commands = gTitleCardDisplayListCursor;
            gTitleCardDisplayListCursor = icon_commands + 1;
            icon_commands->first = 0xE7000000;
            icon_commands->second = 0;
        } while (0);
        visible_index += 1;
        entry_x += spacing;
        texture_x += 16;
        /* The formation sheet starts a second row after its first four icons. */
        if (visible_index == 4) {
            texture_x = 0;
            texture_y = 16;
        }
    }

    if ((alpha == 255) && (D_800E9C0E != 0)) {
        func_000523b4(255);
        if (returning != 0) {
            entry = &D_80213670->entries[selected];
            /*
             * The halfword at +0x20 selects a 13 pixel label strip. Formation labels use
             * position directly.
             */
            strip_width = func_000E4FE4(0x0218E9B4U, 1, 3, (u16)(MENU_IMAGE(entry)->field_20 / 13), 13);
        } else {
            strip_width = func_000E4FE4(0x02093576U, 2, 11, position, 13);
        }

        /* Reserve the rectangle at packet 2 and fill it after centering the strip. */
        strip_rect = 0xE4000270;
        strip_commands = gTitleCardDisplayListCursor;
        gTitleCardDisplayListCursor = strip_commands + 1;
        gTitleCardDisplayListCursor = strip_commands + 2;
        gTitleCardDisplayListCursor = strip_commands + 3;
        gTitleCardDisplayListCursor = strip_commands + 4;
        strip_commands[3].first = 0xE1000000;
        gTitleCardDisplayListCursor = strip_commands + 5;
        strip_commands[0].first = 0xE7000000;
        strip_commands[0].second = 0;
        strip_commands[1].first = 0xE7000000;
        strip_commands[1].second = 0;
        strip_commands[3].second = 0;
        strip_commands[4].first = 0xF1000000;
        strip_commands[4].second = 0x04000400;
        strip_commands[5].first = 0xE7000000;
        strip_commands[5].second = 0;
        gTitleCardDisplayListCursor = strip_commands + 6;
        gTitleCardDisplayListCursor = strip_commands + 7;
        strip_commands[6].first = 0xE7000000;
        strip_commands[6].second = 0;

        entry_x = x + (18 - (s32)strip_width) / 2 + (position * spacing);
        strip_commands[2].first = COMBAT_DRAW_FIELD((entry_x + strip_width) * 4, 12, 12) | strip_rect;
        strip_commands[2].second = COMBAT_DRAW_FIELD(entry_x * 4, 12, 12) | 0x23C;
    }
}
