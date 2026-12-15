/*
 * Cutscene panel draw callbacks and subject labels.
 * The callback index selects a signed alpha at Panel offset 0x18 + 2 * index. field2C and
 * field30 are the current left and top edges. The clock, group year and event date are
 * refreshed on visible passes. Preset 17 draws text prepared when it opened.
 *
 * For list layout edits, keep PanelContent.field5F6 (row spacing) aligned with the panel
 * height and cursor spacing. The list builders put the visible window at rows[0]. Choices
 * and subject labels instead index the full row array from field5F1. Subject detail uses
 * its own 17 unit stride and changes width after three rows.
 */

#include "common/types.h"
#include "game/chapter_card.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_panel_labels.h"
#include "game/cutscene_panels.h"
#include "game/ovl14_names.h"
#include "game/scenario_loader_draw.h"

const u8 D_8023E0DC[12] = "0123456789";
static const u32 s_digit_padding[2] = { 0 };

static const char *const D_8023E0F0[16] = {
    D_8023E3A0.kingdom_of_palatinus, D_8023E3A0.central_division,
    D_8023E3A0.western_division, D_8023E3A0.eastern_division,
    D_8023E3A0.southern_division, D_8023E3A0.eastern_orthodox_church,
    D_8023E3A0.revolutionary_army, D_8023E3A0.holy_lodis_empire,
    D_8023E3A0.caliginous_order, D_8023E3A0.pope,
    D_8023E3A0.king, D_8023E3A0.progenitor,
    D_8023E3A0.heir, D_8023E3A0.second_prince,
    D_8023E3A0.empty, D_8023E3A0.rebel,
};

static const u8 rodata_0029a070[16] = "Saldian\0Virago";

void *cutscene_find_character_by_class(s32);
void *resource_alloc(u32 bytes);
void cutscene_panel_format_play_time(void *content);
void func_0004f2ac(u8 *text, s32 x, s32 y);
PanelContent *cutscene_panel_format_group_year(PanelContent *, s32);
void func_00052ae8(Panel *, PanelContent *);
PanelContent *cutscene_panel_format_event_date(PanelContent *, int);
void panel_draw_selection_cursor(s32 x, s32 y);
int event_flag_test(s16 flag);
void cutscene_panel_draw_focused_subject_sprite(s16 x, s16 y, u8 a);
void cutscene_panel_draw_three_part_background(u8, s32, s32, s32, s32);
u8 func_00042c30(void);
void cutscene_panel_draw_class_sprite(Panel *);

/* === Subject names and label rows === */

/*
 * Return the display name for a subject ID, possibly null on a lookup miss. The class
 * lookup checks the two character arrays in order and falls back to
 * g_unique_character_names for IDs at or above 0x54.
 */
static inline u8 *subject_name(s16 subject)
{
    u8 *name;

    /* These two remaps affect name lookup only. The paragraph and age use the original ID. */
    if (subject == 0xDC) {
        subject = 0x6D;
    }
    if (subject == 0xDD) {
        subject = 0x63;
    }
    name = cutscene_find_character_by_class(subject);
    /* Only a miss for 0x51 retries the two following classes in order. */
    if (subject == 0x51) {
        if (name == 0) {
            name = cutscene_find_character_by_class(0x52);
            if (name == 0) {
                name = cutscene_find_character_by_class(0x53);
            }
        }
    }
    /* Force Saldian at offset zero or Virago at offset eight, even on a hit. */
    if (subject == 0x4D) {
        name = (u8 *)rodata_0029a070;
    } else if (subject == 0x64) {
        name = (u8 *)rodata_0029a070 + 8;
    }
    return name;
}

/* Return the same display name for a supplied subject ID, including token 0x878D lookups. */
u8 *cutscene_panel_get_subject_name(s16 subject)
{
    return subject_name(subject);
}

/*
 * Attach and return the three display rows for presets 8 and 10. field23D selects the
 * focused subject. Its bytes at offsets 2 and 3 index two labels, and field2C supplies the
 * ID used to resolve the name.
 */
PanelContent *cutscene_panel_init_subject_labels(Panel *panel, s32 key)
{
    PanelSubject *subject = g_cutscene_panel_position_state->subjects[g_cutscene_panel_position_state->field23D];
    s32 display_key;
    PanelContent *content;
    u8 *third;

    panel->content = resource_alloc(sizeof(PanelContent));
    bzero(panel->content, sizeof(PanelContent));
    /* KMC barrier: group the key initialization with the first layout byte. */
    do {
        content = panel->content;
        display_key = key & 0xFF;
        content->key = key;
        content->field5F3 = 26;
    } while (0);
    content->field5F6 = 16;
    content->field5FE = 2;
    /* The callbacks use three visible rows even though the stored total below is five. */
    content->field5F4 = 3;
    /* KMC retains the observed low-byte mask for this byte store. */
    *(volatile u8 *)&content->field5FD = display_key;
    content->field5F0 = 0;
    panel->field25 = 5;
    content->field5F5 = 5;
    content->field5F2 = 0x30;
    /* Each label must fit in 0x24 bytes including its terminator. The name starts at 0x48. */
    strcpy_0002c950((unsigned char *)content->text, (const unsigned char *)D_8023E0F0[subject->pad00[2]]);
    strcpy_0002c950((unsigned char *)content->text + 0x24, (const unsigned char *)D_8023E0F0[subject->pad00[3]]);
    {
        s8 *label = (s8 *)subject_name(subject->field2C);
        third = content->text + 0x48;
        strcpy_0002c950((unsigned char *)third, (const unsigned char *)label);
    }
    content->rows[0] = content->text;
    content->rows[1] = content->text + 0x24;
    content->rows[2] = third;
    /* Two zero bytes in each label put the name in the middle row. */
    if (!content->rows[0][0] && !content->rows[0][1] &&
        !content->rows[1][0] && !content->rows[1][1]) {
        u8 *second = content->rows[1];
        content->rows[1] = third;
        content->rows[2] = second;
    }
    return content;
}

/* === Clock and date headers === */

/* Refresh the preset 13 clock in the text at offset zero, then draw its row and strip 1. */
void cutscene_panel_draw_play_time(Panel *panel, s32 index)
{
    if (PANEL_ALPHA(panel, index) != 0) {
        cutscene_panel_format_play_time(panel->content);
        func_000523b4(PANEL_ALPHA(panel, index));
        func_0004f2ac(panel->content->rows[0], panel->field2C + 4, panel->field30 + 4);
        cutscene_panel_draw_header_strip(1, panel);
    }
}

/* Refresh preset 14 from the selected month group in field1A on each nonzero alpha pass. */
void cutscene_panel_draw_group_year(Panel *panel, s32 index)
{
    if (PANEL_ALPHA(panel, index) != 0) {
        PanelContent *content = panel->content;
        cutscene_panel_format_group_year(content, g_cutscene_panel_params->field1A);
        func_000523b4(PANEL_ALPHA(panel, index));
        func_0004f2ac(panel->content->rows[0], panel->field2C + 4, panel->field30 + 4);
        func_00052ae8(panel, content);
    }
}

/* Refresh presets 15 and 24 from field1C, a display line that counts month headings. */
void cutscene_panel_draw_event_date(Panel *panel, s32 index)
{
    if (PANEL_ALPHA(panel, index) != 0) {
        PanelContent *content = panel->content;
        cutscene_panel_format_event_date(content, g_cutscene_panel_params->field1C);
        func_000523b4(PANEL_ALPHA(panel, index));
        func_0004f2ac(panel->content->rows[0], panel->field2C + 4, panel->field30 + 4);
        func_00052ae8(panel, content);
    }
}

/*
 * Draw the preset 17 date and quoted title 17 units apart. Both pointers are read even
 * though cutscene_panel_open sets field5F5 to one.
 */
void cutscene_panel_draw_event_date_and_title(Panel *panel, s32 index)
{
    s32 row;
    if (PANEL_ALPHA(panel, index) != 0) {
        func_000523b4(PANEL_ALPHA(panel, index));
        for (row = 0; row < 2; row++) {
            func_0004f2ac(panel->content->rows[row], panel->field2C + 4, panel->field30 + 6 + row * 0x11);
        }
    }
}

/* === Scrollable lists === */

/*
 * Draw the current window and cursor for groups (6), filtered titles (11) or dated events
 * (16). The low key byte saved in field5FD selects the text and cursor insets.
 */
void cutscene_panel_draw_list(Panel *panel, s32 index)
{
    s32 x = 0;
    s32 y = 0;
    s32 cursor_x = 0;
    s32 row;
    s32 selected;
    PanelContent *content;
    s16 kind;

    if (PANEL_ALPHA(panel, index) == 0) {
        return;
    }
    content = panel->content;
    kind = content->field5FD;
    switch (kind) {
    case 6:
        x = panel->field2C + 8;
        y = panel->field30 + 8;
        cursor_x = panel->field2C + 2;
        break;
    case 11:
        x = panel->field2C + 22;
        y = panel->field30 + 6;
        cursor_x = panel->field2C;
        break;
    case 16:
        x = panel->field2C + 8;
        y = panel->field30 + 8;
        cursor_x = panel->field2C + 3;
        break;
    }
    /* Subtract the window start to get the cursor row, counting headings too. */
    selected = content->field5FC - content->field5F1;
    func_000523b4(PANEL_ALPHA(panel, index));
    for (row = 0; row < content->field5F4; row++) {
        /* Check against the full list length, then read the already rebased local pointer. */
        if (content->field5F1 + row < content->field5F5) {
            func_0004f2ac(panel->content->rows[row], x, y + row * content->field5F6);
        }
    }
    panel_draw_selection_cursor(cursor_x, y + selected * content->field5F6);
    if (kind == 11) {
        /*
         * Mirror the bank test in cutscene_panel_open. The flag shifts the menu row that
         * selects title entry 6 and strip 5. Entry 3 uses strip 2.
         */
        s32 flag = event_flag_test(1) == 1;
        if (g_cutscene_panel_params->field18 != flag + 1) {
            cutscene_panel_draw_header_strip(2, panel);
        } else {
            cutscene_panel_draw_header_strip(5, panel);
        }
    } else {
        /* Both month groups and dated events request both strips. */
        cutscene_panel_draw_header_strip(3, panel);
        cutscene_panel_draw_header_strip(4, panel);
    }
}

/* === Subject views and framed text === */

/* Preset 8 draws the focused sprite with the same alpha as its three labels. */
void cutscene_panel_draw_subject_with_fading_sprite(Panel *panel, s32 index)
{
    if (PANEL_ALPHA(panel, index) != 0) {
        s32 x = panel->field2C;
        s32 y = panel->field30;
        PanelContent *content = panel->content;
        s32 row;
        func_000523b4(PANEL_ALPHA(panel, index));
        /* The low byte carries alpha alongside the three 0xC8 color components. */
        COMBAT_DRAW_PAIR(0xFA000000, (u8)PANEL_ALPHA(panel, index) | 0xC8C8C800);
        COMBAT_DRAW_PAIR(0xFC11FE23, 0xFFFFF3F9);
        for (row = 0; row < content->field5F4; row++) {
            s32 line = content->field5F1 + row;
            if (line < content->field5F5) {
                s32 dy = row * content->field5F6;
                /* The first label is two units below the top. Preset 10 uses one instead. */
                dy += 2;
                func_0004f2ac(panel->content->rows[line], x + 0x2B, y + dy);
            }
        }
        cutscene_panel_draw_focused_subject_sprite(x, y, (u8)PANEL_ALPHA(panel, index));
        func_00052ae8(panel, content);
    }
}

/* Preset 10 passes full sprite alpha even on a pass that omits the labels. */
void cutscene_panel_draw_subject_with_opaque_sprite(Panel *panel, s32 index)
{
    s32 x = panel->field2C;
    s32 y = panel->field30;
    if (PANEL_ALPHA(panel, index) != 0) {
        PanelContent *content = panel->content;
        s32 row;
        func_000523b4(PANEL_ALPHA(panel, index));
        COMBAT_DRAW_PAIR(0xFA000000, (u8)PANEL_ALPHA(panel, index) | 0xC8C8C800);
        COMBAT_DRAW_PAIR(0xFC11FE23, 0xFFFFF3F9);
        for (row = 0; row < content->field5F4; row++) {
            s32 line = content->field5F1 + row;
            if (line < content->field5F5) {
                s32 dy = row * content->field5F6;
                dy += 1;
                func_0004f2ac(panel->content->rows[line], x + 0x2B, y + dy);
            }
        }
        cutscene_panel_draw_focused_subject_sprite(x, y, 0xFF);
        func_00052ae8(panel, content);
    } else {
        func_000523b4(0);
        cutscene_panel_draw_focused_subject_sprite(x, y, 0xFF);
    }
}

/* Draw preset 5's frame on every pass and its text and class sprite at nonzero alpha. */
void cutscene_panel_draw_framed_text(Panel *panel, s32 index)
{

    cutscene_panel_draw_three_part_background((u8)PANEL_ALPHA(panel, index), panel->field2C, panel->field30, panel->field34, panel->field38);
    if (PANEL_ALPHA(panel, index) != 0) {
        s32 x = panel->field2C;
        s32 y = panel->field30;
        PanelContent *content = panel->content;
        s32 row;

        func_000523b4(PANEL_ALPHA(panel, index));
        if (func_00042c30() == 1) {
            u32 color = 0xC8C8C800;
            u32 combine = 0xFC11FE23;
            CombatDrawCommand *command = g_display_list_cursor;
            u8 alpha;

            gTitleCardDisplayListCursor = command + 1;
            command[0].first = 0xFA000000;
            alpha = (u8)PANEL_ALPHA(panel, index);
            gTitleCardDisplayListCursor = command + 2;
            command[1].first = combine;
            command[1].second = 0xFFFFF3F9;
            command[0].second = color | alpha;
        }

        /* Start at (x + 8, y + 5) and advance by the stored stride. */
        for (row = 0; row < content->field5F4; row++) {
            s32 line = content->field5F1 + row;
            s32 row_x = x + 8;

            if (line < content->field5F5) {
                s32 distance = row * content->field5F6;
                u8 *text = panel->content->rows[line];

                distance += 5;
                func_0004f2ac(text, row_x, y + distance);
            }
        }
        func_00052ae8(panel, content);
        cutscene_panel_draw_class_sprite(panel);
    }
}

/*
 * Draw preset 9 around the focused sprite. Keep the first three rows aligned with the 18
 * column wrap test in cutscene_panel_expand_and_wrap_text. Rows four through seven use the
 * 23 column width.
 */
void cutscene_panel_draw_subject_text(Panel *panel, s32 index)
{
    s32 x = panel->field2C;
    s32 y = panel->field30;
    if (PANEL_ALPHA(panel, index) != 0) {
        PanelContent *content = panel->content;
        s32 row;
        func_000523b4(PANEL_ALPHA(panel, index));
        if (func_00042c30() == 1) {
            COMBAT_DRAW_PAIR(0xFA000000, (u8)PANEL_ALPHA(panel, index) | 0xC8C8C800);
            COMBAT_DRAW_PAIR(0xFC11FE23, 0xFFFFF3F9);
        }
        /* The loop uses the wrapped total. Only row indices 0 through 6 issue text draws. */
        for (row = 0; row < content->field5F5; row++) {
            u8 *text = panel->content->rows[content->field5F1 + row];
            s32 dy = row * 17 + 8;
            /* Start beside the sprite at x + 54, then use x + 2 once the text clears it. */
            if (row < 3) {
                /* Keep the x coordinate and content pointer in their original registers. */
                do {
                    func_0004f2ac(text, x + 0x36, y + dy);
                } while (0);
            } else if (row < 7) {
                func_0004f2ac(text, x + 2, y + dy);
            }
        }
    } else {
        func_000523b4(0);
    }
    /* The sprite call stays outside the text alpha test. */
    cutscene_panel_draw_focused_subject_sprite(x + 10, y + 8, 0xFF);
}

/*
 * Draw presets 4 and 7. The signed choice indexes visible rows. When flag 1 is clear, the
 * string lookup skips the first entry without adding that offset to the cursor.
 */
void cutscene_panel_draw_choices(Panel *panel, s32 index)
{
    s16 state = PANEL_ALPHA(panel, index);

    if (state != 0) {
        PanelContent *content = panel->content;
        s32 indicator_offset = (s8)panel->field22 * content->field5F6 + 6;
        s32 x = panel->field2C;
        s32 y = panel->field30;
        s32 row;

        func_000523b4(state);
        for (row = 0; row < content->field5F4; row++) {
            /* The constructor advances field5F1 when it omits the first choice. */
            s32 line = content->field5F1 + row;

            if (line < content->field5F5) {
                s32 distance = 6;
                s32 stride = content->field5F6;
                u8 *text;

                distance += row * stride;
                text = panel->content->rows[line];
                /* Draw twice at the same position, rereading the stride. */
                func_0004f2ac(text, x + 22, y + distance);
                stride = content->field5F6;
                distance = row * stride;
                distance += 6;
                func_0004f2ac(text, x + 22, y + distance);
            }
        }
        /* Text starts at y + 6 and the cursor at y + 8. Both use the same row spacing. */
        panel_draw_selection_cursor(x, (y + indicator_offset) + 2);
        /* On visible passes, set bit 0x08 for the tail and clear it elsewhere. */
        if (panel == panel_list_get_tail()) {
            panel->flags |= 8;
        } else {
            panel->flags &= ~8;
        }
        cutscene_panel_draw_header_strip(0, panel);
    }
}
