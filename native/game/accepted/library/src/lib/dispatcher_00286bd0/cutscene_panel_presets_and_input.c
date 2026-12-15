/*
 * Scripted cutscene panels, menu choices and the dated event reader.
 * cutscene_panel_open builds a panel for one of 14 scene slots. PanelSlot records its full
 * content key, source buffers and last signed result. The active panel is matched by key,
 * then the low byte selects the input handler. A preset number can differ from that byte,
 * especially when restoring a list.
 *
 * In g_cutscene_panel_params, field18 is the visible menu choice. The month and filtered
 * title lists share selection field1A and start field20. Event lines use field1C and
 * field22. field24 stores the selected text and field67 keeps a filtered title's original
 * paragraph index.
 *
 * When changing which choices appear, check flag 1 in construction, submission, title bank
 * selection and drawing. When changing a list height, check the row builders, the
 * rectangle, the 17 unit stride and the heading corrections in func_00298B70.
 */

#include "common/bcopy.h"
#include "game/boot_display_frame_buffers.h"
#include "game/boot_memory_copy.h"
#include "game/combat_draw.h"
#include "game/cutscene_panel_timestamp.h"
#include "game/cutscene_panels.h"
#include "game/cutscene_scene.h"
#include "game/dispatch_view.h"
#include "game/panel_constructor.h"
#include "game/sound_channel.h"
#include "game/story_event_entry.h"

typedef float f32;

typedef struct PanelRect {
    s16 left, top, right, bottom;
} PanelRect;

extern u8 D_8023E5FF[];
extern u8 D_8022A99A;
extern u16 D_800E8100;
extern u16 D_800E8700;
extern SoundChannel D_800EB1F0;
extern u16 D_800C4B28;
extern u16 D_800E79B0;
extern void *D_8018F1A4;
/* Ordinary access to the counter also exposed through the title-card volatile view. */
extern u16 gCardMatrixCount;
extern u16 D_800E79E0;
extern CombatDrawVertex *D_80197178;

s32 event_flag_test(s16);
void *resource_alloc(u32);
void *func_0002CD70(void *, s32, u32);
void cutscene_panel_set_grid_focus_mode(u8 mode);
void cutscene_panel_draw_play_time(Panel *, s32);
void cutscene_panel_draw_group_year(Panel *, s32);
void cutscene_panel_draw_event_date(Panel *, s32);
void cutscene_panel_draw_event_date_and_title(Panel *, s32);
void cutscene_panel_draw_list(Panel *, s32);
void cutscene_panel_draw_subject_with_fading_sprite(Panel *, s32);
void cutscene_panel_draw_subject_with_opaque_sprite(Panel *, s32);
void cutscene_panel_draw_subject_text(Panel *, s32);
void *cutscene_panel_load_filtered_titles(s32, u16 *, PanelSlot *);
void cutscene_panel_copy_list_window(struct PanelContent *, u16, struct PanelSlot *);
void *cutscene_panel_load_paragraph_rows(s32 entry, s32 paragraph, u16 *count, PanelSlot *slot);
void *cutscene_panel_alloc_play_time_text(void);
s16 cutscene_panel_event_group_start_or_count(s32);
s16 cutscene_panel_format_event_groups(PanelContent *content, s32 section, PanelSlot *slot);
PanelContent *cutscene_panel_format_group_year(PanelContent *, s32);
s16 cutscene_panel_event_index_for_line(s32);
s32 cutscene_panel_first_event_line_in_group(s32);
PanelContent *cutscene_panel_format_event_date(PanelContent *, s32);
PanelContent *cutscene_panel_format_event_date_and_title(PanelContent *content, s32 line);
PanelContent *cutscene_panel_load_subject_text(Panel *, s32);
PanelContent *cutscene_panel_init_wrapped_content(Panel *, s32, void *, u16);
PanelContent *cutscene_panel_init_list_content(Panel *, s32, PanelSlot *);
struct PanelContent * cutscene_panel_alloc_content(struct Panel *, s32, u8);
PanelContent *cutscene_panel_init_subject_labels(Panel *panel, s32 key);
void func_00052284(struct Panel *);
void func_0003fb94(SoundChannel *, s32);
s32 cutscene_panel_is_event_heading(s32);
void cutscene_script_save_panel_context(void);
s32 panel_list_update_input(void);
s32 cutscene_script_is_missing_or_nested(void);
void cutscene_panel_draw_scrollbar(Panel *);

/* === Placement and list order === */

/*
 * Write the small subject panel origin to x0 and y0 and its collapse point to x1 and y1.
 * Positions 0 through 3 select the four layouts. Other values leave the outputs untouched.
 * The opener and selection handler repeat these coordinates.
 */
void cutscene_panel_get_subject_anchors(s16 k, s16 *x0, s16 *y0, s16 *x1, s16 *y1) {
    switch (k) {
        case 0:
            *x0 = 0x9E;
            *y0 = 0x9B;
            *x1 = 0x126;
            *y1 = 0xCD;
            break;
        case 1:
            *x0 = 0x1C;
            *y0 = 0x9B;
            *x1 = 0x1C;
            *y1 = 0xCD;
            break;
        case 2:
            *x0 = 0x9E;
            *y0 = 0x1D;
            *x1 = 0x126;
            *y1 = 0x1D;
            break;
        case 3:
            *x0 = 0x1C;
            *y0 = 0x1D;
            *x1 = 0x1C;
            *y1 = 0x1D;
            break;
    }
}

/*
 * Move an already linked panel n to the first position, repairing both neighboring links.
 * This changes which panel is at the tail when n was last.
 */
void cutscene_panel_move_to_list_head(Panel *n) {
    if (g_panel_list->link04 != n) {
        Panel *nx = n->link04;
        Panel *pv = n->link00;
        if (nx != 0) {
            nx->link00 = pv;
        }
        pv->link04 = nx;
        n->link00 = 0;
        n->link04 = g_panel_list->link04;
        g_panel_list->link04->link00 = n;
        g_panel_list->link04 = n;
    }
}

/*
 * Place the live panel in slot directly at its target edges. Set full alpha, clear the
 * motion state and synchronize the floating point edges and steps in pad5C.
 */
void cutscene_panel_snap_slot_to_target(u8 slot) {
    Panel *panel = g_cutscene_scene_manager->panel_slots[slot]->panel;
    volatile Panel *edges = panel;
    f32 *values = (f32 *)panel->pad5C;
    f32 d0;
    f32 d1;
    f32 d2;
    f32 d3;
    /* Copy each edge before subtracting. Stable targets give four zero steps. */
    edges->field2C = edges->field3C;
    d0 = (f32)(edges->field3C - edges->field2C) / 8.0f;
    edges->field30 = edges->field40;
    d1 = (f32)(edges->field40 - edges->field30) / 8.0f;
    edges->field34 = edges->field44;
    d2 = (f32)(edges->field44 - edges->field34) / 8.0f;
    edges->field38 = edges->field48;
    d3 = (f32)(edges->field48 - edges->field38) / 8.0f;
    panel->field28 = 0;
    values[0] = panel->field2C;
    values[1] = panel->field30;
    values[2] = panel->field34;
    values[3] = panel->field38;
    panel->field18 = 0xFF;
    panel->field26 |= 1;
    values[4] = d0;
    values[5] = d1;
    values[6] = d2;
    values[7] = d3;
}

/*
 * Treat data as a Panel. When event_flag_test(1) differs from 1, skip the first string and
 * remove one visible choice. Presets 4 and 7 repeat the adjustment in cutscene_panel_open.
 */
void cutscene_panel_apply_first_row_gate(u8 *data) {
    Panel *panel = (Panel *)data;

    if (event_flag_test(1) != 1) {
        PanelContent *content = panel->content;
        content->field5F4--;
        content->field5F1++;
        panel->field25--;
    }
}

/* === Script panel presets === */

/*
 * Open a preset from 4 through 24 in a scene slot from 0 through 13. The common tail
 * dereferences panel, so the caller must supply a supported preset. Most cases start with
 * choice zero and a signed cancel value of -2.
 */
/* Keep separate flag-clear tails so KMC can merge them after scheduling. */
void cutscene_panel_open(s32 slot, s32 preset)
{
    Panel *panel = 0;
    register PanelSlot *record;
    PanelContent *content;
    PanelRect first, second;
    struct {
        u16 selection;
        /* Preserve the observed frame extent around the selection halfword. */
        u8 reserve[16];
    } frame;

    /* Slot cleanup frees the buffers and record. The panel closes separately. */
    cutscene_panel_free_slot(slot);
    record = resource_alloc(sizeof(*record));
    g_cutscene_scene_manager->panel_slots[slot] = record;
    bzero(record, sizeof(*record));

    switch (preset) {
    /* Both choice menus start in state 6. Only key 4 uses the local submission rules. */
    case 4:
    case 7: {
        u16 initial;
        panel = func_00051eb0(0x400, 0, cutscene_panel_draw_choices, 0x20, 0x5E, 0x20, 0x5E, 0x20, 0x5E, 0x78, 0xA0);
        content = cutscene_panel_load_content(panel, (preset + 0x400) | 0x20000);
        panel->field23 = 0;
        panel->field22 = 0;
        panel->field24 = -2;
        /* Restore the visible choice before applying the physical row offset. */
        initial = g_cutscene_panel_params->field18;
        if (initial != 0) {
            panel->field22 = initial;
        }
        /* Hide the first row and reduce the choice count when flag 1 is clear. */
        if (event_flag_test(1) != 1) {
            PanelContent *current = panel->content;
            current->field5F4--;
            current->field5F1++;
            panel->field25--;
        }
        /* Fit the bottom edge to the surviving rows plus eight units of padding. */
        panel->field48 = panel->field40 + content->field5F6 * content->field5F4 + 8;
        break;
    }
    case 5:
        /* Preset 5 puts the framed text first in the list, ahead of the other panels. */
        panel = panel_create(0, 0, cutscene_panel_draw_framed_text, 0x18, 0x13, 0x124, 0x50);
        if (g_panel_list->link04 != panel) {
            Panel *link04 = panel->link04;
            Panel *link00 = panel->link00;
            PanelList *list;
            if (link04 != 0) {
                link04->link00 = link00;
            }
            list = g_panel_list;
            link00->link04 = link04;
            panel->link00 = 0;
            panel->link04 = list->link04;
            list->link04->link00 = panel;
            list->link04 = panel;
        }
        /* Load entry 0 section 13, then use key 5 for status and input dispatch. */
        cutscene_panel_load_content(panel, 0xD)->key = 5;
        panel->flags |= 3;
        break;
    case 6:
        /* Show five month groups and restore the window for a nonzero selection. */
        g_cutscene_panel_params->field65 = 0x80;
        panel = func_00051eb0(0x400, 0, cutscene_panel_draw_list, 0x122, 0x7A, 0x122, 0x7A, 0x7F, 0x7A, 0x122, 0xDC);
        content = cutscene_panel_init_list_content(panel, preset + 0x400, record);
        /* Group 121 is out of range, so this returns the group count. */
        content->field5F5 = cutscene_panel_event_group_start_or_count(0x79);
        if (g_cutscene_panel_params->field1A != 0) {
            content->field5F1 = g_cutscene_panel_params->field20;
            content->field5FC = g_cutscene_panel_params->field1A;
            cutscene_panel_format_event_groups(content, content->field5F1, record);
        }
        panel->field23 = 0;
        panel->field22 = 0;
        panel->field24 = -2;
        break;
    case 8:
    case 10: {
        /* Focus the candidate. first.right and first.bottom give the collapse point. */
        g_cutscene_panel_position_state->field23D = g_cutscene_panel_position_state->field23E;
        cutscene_panel_set_grid_focus_mode(1);
        switch (g_cutscene_panel_position_state->position) {
        case 0:
            first.left = 0x9E;
            first.top = 0x9B;
            first.right = 0x126;
            first.bottom = 0xCD;
            break;
        case 1:
            first.left = 0x1C;
            first.top = 0x9B;
            first.right = 0x1C;
            first.bottom = 0xCD;
            break;
        case 2:
            first.left = 0x9E;
            first.top = 0x1D;
            first.right = 0x126;
            first.bottom = 0x1D;
            break;
        case 3:
            first.left = 0x1C;
            first.top = 0x1D;
            first.right = 0x1C;
            first.bottom = 0x1D;
            break;
        }
        {
            /* Indirect coordinate reads let KMC reuse the halfwords in the merged call tail. */
            s16 *left = &first.left;
            s16 *top = &first.top;
            /*
             * Both targets are 0x88 by 0x32. Preset 8 opens from a point, and 10 shrinks
             * from the detail rectangle with an opaque sprite.
             */
            if (preset == 8) {
                s16 right = first.right;
                s16 bottom = first.bottom;
                panel = func_00051eb0(0x100, 0, cutscene_panel_draw_subject_with_fading_sprite, right, bottom, right, bottom,
                                      *left, *top, (s16)(*left + 0x88), (s16)(*top + 0x32));
            } else {
                panel = func_00051eb0(0x100, 0, cutscene_panel_draw_subject_with_opaque_sprite, 0x1C, 0x58, 0x122, 0xDC,
                                      *left, *top, (s16)(*left + 0x88), (s16)(*top + 0x32));
            }
        }
        cutscene_panel_init_subject_labels(panel, preset + 0x100);
        panel->field23 = 0;
        panel->field22 = 0;
        panel->field24 = -2;
        break;
    }
    case 9: {
        s32 left, top;
        /* Expand the label rectangle into the detail view for this position. */
        switch (g_cutscene_panel_position_state->position) {
        case 0:
            second.left = 0x9E;
            second.top = 0x9B;
            second.right = 0x126;
            second.bottom = 0xCD;
            break;
        case 1:
            second.left = 0x1C;
            second.top = 0x9B;
            second.right = 0x1C;
            second.bottom = 0xCD;
            break;
        case 2:
            second.left = 0x9E;
            second.top = 0x1D;
            second.right = 0x126;
            second.bottom = 0x1D;
            break;
        case 3:
            second.left = 0x1C;
            second.top = 0x1D;
            second.right = 0x1C;
            second.bottom = 0x1D;
            break;
        }
        left = second.left;
        top = second.top;
        panel = func_00051eb0(0x100, 0, cutscene_panel_draw_subject_text, left, top,
                              (s16)(left + 0x88), (s16)(top + 0x32),
                              0x1C, 0x58, 0x122, 0xDC);
        content = cutscene_panel_load_subject_text(panel, preset + 0x100);
        panel->field24 = -2;
        panel->field23 = 0;
        panel->field22 = 0;
        content->field5F6 = 0x11;
        break;
    }
    case 11: {
        s32 mode;
        g_cutscene_panel_params->field65 = 0x80;
        panel = func_00051eb0(0x400, 0, cutscene_panel_draw_list, 0x11E, 0x5E, 0x11E, 0x5E, 0x7F, 0x5E, 0x11E, 0xDC);
        /*
         * Start with 64 set bits. Story commands 0x1C and 0x1D can set and clear them.
         * Physical title row zero always survives. Row r above zero uses bit r minus one.
         */
        func_0002CD70(D_8023E5FF, 0xFF, 8);
        /*
         * Pair story row 0x43 entry 5 with title bank 3, or entry 4 with bank 6. Flag 1
         * moves the bank 6 choice from visible row 1 to row 2 when set.
         */
        if (g_cutscene_panel_params->field18 != event_flag_test(1) + 1) {
            story_event_run_entry_with_saved_context(0x43, 5);
            mode = 3;
        } else {
            story_event_run_entry_with_saved_context(0x43, 4);
            mode = 6;
        }
        /* KMC barrier: preserves call delay slot scheduling. */
        do {
            record->field08 = cutscene_panel_load_filtered_titles(mode, &frame.selection, record);
        } while (0);
        content = cutscene_panel_init_list_content(panel, preset + 0x400, record);
        /* Restore the compact selection and first visible row used by this filtered list. */
        if (g_cutscene_panel_params->field1A != 0) {
            content->field5F1 = g_cutscene_panel_params->field20;
            content->field5FC = g_cutscene_panel_params->field1A;
            cutscene_panel_copy_list_window(content, content->field5F1, record);
        }
        /* The loader wrote the retained row count to the selection halfword. */
        content->field5F5 = frame.selection;
        panel->field23 = 0;
        panel->field22 = 0;
        panel->field24 = -2;
        break;
    }
    case 12: {
        s32 mode;
        u8 index;
        panel = func_00051eb0(0x100, 0, func_00052484, 0x1A, 0x58, 0x1A, 0x58, 0x1A, 0x58, 0x120, 0xDC);
        /*
         * Recheck the same menu branch. Title banks 3 and 6 pair with detail banks 4 and
         * 7. field67 is the original zero based row before filtering.
         */
        if (g_cutscene_panel_params->field18 != event_flag_test(1) + 1) {
            mode = 4;
            index = g_cutscene_panel_params->field67;
        } else {
            mode = 7;
            index = g_cutscene_panel_params->field67;
        }
        record->field08 = cutscene_panel_load_paragraph_rows(mode, index, &frame.selection, record);
        /* Keep the reload after writing the returned pointer. */
        cutscene_panel_init_wrapped_content(panel, preset + 0x100, *(void *volatile *)&record->field08, frame.selection);
        panel->field23 = 0;
        panel->field22 = 0;
        panel->field24 = -2;
        break;
    }
    case 13: {
        void *data;
        /* Place the clock at the list head. Its draw callback rebuilds the single line. */
        panel = func_00051eb0(0, 0, cutscene_panel_draw_play_time, 0x120, 0x60, 0x120, 0x76, 0xC2, 0x60, 0x120, 0x76);
        if (g_panel_list->link04 != panel) {
            Panel *link04 = panel->link04;
            Panel *link00 = panel->link00;
            PanelList *list;
            if (link04 != 0) {
                link04->link00 = link00;
            }
            list = g_panel_list;
            link00->link04 = link04;
            panel->link00 = 0;
            panel->link04 = list->link04;
            list->link04->link00 = panel;
            list->link04 = panel;
        }
        data = cutscene_panel_alloc_play_time_text();
        record->field08 = data;
        cutscene_panel_init_wrapped_content(panel, preset, data, 1)->field5F5 = 1;
        panel->field23 = 0;
        panel->field22 = 0;
        panel->field24 = -2;
        break;
    }
    case 14: {
        PanelContent *helpContent;
        panel = func_00051eb0(0, 0, cutscene_panel_draw_group_year, 0x122, 0x58, 0x122, 0x58, 0x7F, 0x58, 0x122, 0x6E);
        helpContent = cutscene_panel_alloc_content(panel, preset, 1);
        /* Seed with group zero. Visible draws use the group in field1A. */
        cutscene_panel_format_group_year(helpContent, 0);
        helpContent->field5F5 = 1;
        panel->field23 = 0;
        panel->field22 = 0;
        panel->field24 = -2;
        break;
    }
    case 15:
    case 24: {
        PanelContent *detailContent;
        /*
         * Preset 15 starts at a point and 24 starts at the taller date and title
         * rectangle. Both finish at the same one row date rectangle.
         */
        if (preset == 15) {
            panel = func_00051eb0(0, 0, cutscene_panel_draw_event_date, 0x1F, 0x14, 0x1F, 0x14, 0x1F, 0x14, 0x121, 0x32);
        } else {
            panel = func_00051eb0(0, 0, cutscene_panel_draw_event_date, 0x1F, 0x14, 0x121, 0x40, 0x1F, 0x14, 0x121, 0x32);
        }
        detailContent = cutscene_panel_alloc_content(panel, preset, 1);
        /* The date callback replaces this initial line zero with the current field1C date. */
        cutscene_panel_format_event_date(detailContent, 0);
        detailContent->field5F5 = 1;
        panel->field23 = 0;
        panel->field22 = 0;
        panel->field24 = -2;
        break;
    }
    case 16:
    case 23:
        /* Both presets use key 0x410 and unfiltered entry 1 titles indexed by event ID. */
        panel = func_00051eb0(0x400, 0, cutscene_panel_draw_list, 0x121, 0x47, 0x121, 0x47, 0x1F, 0x47, 0x121, 0xDC);
        record->field08 = cutscene_panel_load_filtered_titles(1, &frame.selection, record);
        content = cutscene_panel_init_list_content(panel, 0x410, record);
        /* A lookup past the end counts headings and events together. */
        content->field5F5 = cutscene_panel_event_index_for_line(0xFFFFFF);
        if (preset == 16) {
            u16 id = g_cutscene_panel_params->field1A;
            /* Group zero keeps the initial heading at line 0 and selection at line 1. */
            if (id == 0) {
                panel->field23 = 0;
                panel->field22 = 0;
                panel->field24 = -2;
                break;
            }
            {
                s32 position = cutscene_panel_first_event_line_in_group(id);
                u8 visible = content->field5F4;
                s32 selected;
                /* KMC barrier: keeps return register separate from comparison copy. */
                do {
                    selected = position;
                } while (0);
                /* Scroll just far enough to show the first event of this group. */
                ((volatile PanelContent *)content)->field5FC = position;
                if ((u8)selected >= visible) {
                    content->field5F1 = selected - visible + 1;
                }
            }
            cutscene_panel_format_event_lines(content, content->field5F1, record);
        } else {
            /* Preset 23 restores both absolute line numbers, including any month headings. */
            content->field5F1 = g_cutscene_panel_params->field22;
            content->field5FC = g_cutscene_panel_params->field1C;
            cutscene_panel_format_event_lines(content, content->field5F1, record);
        }
        panel->field23 = 0;
        panel->field22 = 0;
        panel->field24 = -2;
        break;
    case 17:
        panel = func_00051eb0(0, 0, cutscene_panel_draw_event_date_and_title, 0x1F, 0x14, 0x121, 0x32, 0x1F, 0x14, 0x121, 0x40);
        /* The callback reads two rows even with the total set to one below. */
        content = cutscene_panel_alloc_content(panel, preset, 2);
        cutscene_panel_format_event_date_and_title(content, g_cutscene_panel_params->field1C);
        content->field5F5 = 1;
        panel->field23 = 0;
        panel->field22 = 0;
        panel->field24 = -2;
        break;
    case 18: {
        void *data;
        u16 row;
        s32 key;
        panel = func_00051eb0(0x100, 0, func_00052484, 0x1F, 0x58, 0x1F, 0x58, 0x1F, 0x58, 0x121, 0xDC);
        /*
         * Resolve display line to timestamp, then use its ID byte for the entry 5
         * paragraph. Reordering dates need not move any archive text.
         */
        data = cutscene_panel_load_paragraph_rows(5, cutscene_panel_get_event_timestamp((u8)cutscene_panel_event_index_for_line(g_cutscene_panel_params->field1C))->unk00[0],
                                       &frame.selection, record);
        row = frame.selection;
        key = preset + 0x100;
        record->field08 = data;
        cutscene_panel_init_wrapped_content(panel, key, data, row);
        panel->field23 = 0;
        panel->field22 = 0;
        panel->field24 = -2;
        break;
    }
    case 19:
    case 20:
    case 21:
    case 22:
        /*
         * Presets 19 through 22 all use the current visible choice. Restore the omitted
         * row when flag 1 is clear to obtain the section and key offsets.
         */
        g_cutscene_panel_params->field65 = 0x80;
        frame.selection = g_cutscene_panel_params->field18;
        if (event_flag_test(1) != 1) {
            frame.selection++;
        }
        panel = func_00051eb0(0x200, 0, func_00052484, 0x1F, 0xB4, 0x1F, 0xB4, 0x1F, 0xB4, 0x121, 0xDC);
        /* Entry 0 descriptions start at section 9. Their stored keys start at 0x30213. */
        cutscene_panel_load_content(panel, frame.selection + 9);
        content = panel->content;
        content->key = (frame.selection + 0x13) | 0x30200;
        panel->field24 = -2;
        panel->field23 = 0;
        panel->field22 = 0;
        content->field5F4 = 2;
        break;
    }
    /* All presets set bit 0x08 and publish the final content key for the slot search. */
    panel->flags |= 8;
    /* KMC barrier: preserves saved-register assignment. */
    do {
        record->panel = panel;
        content = panel->content;
        if (content != 0) {
            record->key = content->key;
        }
    } while (0);
}

/*
 * Replace a live slot's text from entry 0. The loader takes the low byte of section + 13
 * and keeps the existing content key.
 */
void cutscene_panel_load_slot_section(s32 slot, s32 section)
{
    cutscene_panel_load_section(g_cutscene_scene_manager->panel_slots[slot]->panel, section + 13);
}

/* === Choice submission and list navigation === */

/*
 * Handle key 4. Return -1 while waiting, except that a choice already equal to the cancel
 * byte keeps that signed result. A submission enters state 4 and sets D_8022A99A to 5.
 */
static s32 func_00298948(Panel *panel)
{
    PanelContent *content;
    s32 status;
    s8 selection = (s8)panel->field24;

    status = -1;
    if (selection == (s8)panel->field22) {
        status = selection;
    }
    content = panel->content;

    switch (content->field5F0) {
    case 4:
        /*
         * Resume input at 2. Script command 0x80000005U with operand 0x70 decrements values
         * of 3 or more, so it takes three such steps to go from 5 to 2.
         */
        if (D_8022A99A != 2) {
            return status;
        }
        D_8022A99A = 0;
        content->field5F0 = 6;
        break;

    case 3:
        func_00052284(panel);
        content->field5F0++;
        break;

    case 6: {
        volatile u16 *pressed;
        u16 buttons;
        s8 previous;
        s8 nextSelection;
        PanelParameters *parameters;
        s32 selectionValue;

        if (panel->field18 != 0xFF) {
            return status;
        }
        /* A value of 1 sends the menu back to the wait state before any button tests. */
        if (D_8022A99A == 1) {
            content->field5F0 = 4;
            break;
        }

        /* The two tests sample the input word separately. */
        pressed = &D_800E8100;
        /* Confirm or cancel can override the result of 20 from 0x1000. */
        if (*pressed & 0x1000) {
            status = 20;
            content->field5F0 = 4;
            D_8022A99A = 5;
        }
        buttons = *pressed;
        if (buttons & 0x8000) {
            /* Account for the hidden first choice. Confirm takes priority. */
            status = (s8)panel->field22;
            status += event_flag_test(1) != 1;
            func_0003fb94(&D_800EB1F0, 3);
            D_8022A99A = 5;
            content->field5F0 = 4;
            break;
        }
        if (buttons & 0x4000) {
            u8 selected = (u8)panel->field24;
            panel->field22 = selected;
            status = (s8)selected;
            func_0003fb94(&D_800EB1F0, 13);
            D_8022A99A = 5;
            content->field5F0 = 4;
            break;
        }

        /* Repeated up wins over down. Neither direction wraps around the menu. */
        buttons = D_800E8700;
        if (buttons & 0x0800) {
            s8 byte = panel->field22;
            s32 observed = byte;
            previous = (u8)byte;
            if (observed != 0) {
                nextSelection = (s8)previous - 1;
            } else {
                nextSelection = 0;
            }
        } else {
            if (!(buttons & 0x0400)) {
                return status;
            }
            {
                s8 byte = panel->field22;
                s32 position = byte;
                /* A direct cast loses a KMC allocation used in the retail frame. */
                s32 savedSelection = (s32)((u32)(u8)byte << 24) >> 24;
                /* Add one only when the next row is below the signed choice count. */
                selectionValue = (s8)panel->field25;
                position++;
                position = position < selectionValue;
                position += savedSelection;
                nextSelection = position;
                previous = savedSelection;
            }
        }
        ((volatile Panel *)panel)->field22 = nextSelection;
        /* Compare the signed new selection with the unsigned prior byte. */
        if ((s8)nextSelection != (u8)previous) {
            func_0003fb94(&D_800EB1F0, 2);
        }
        parameters = g_cutscene_panel_params;
        selectionValue = (s8)panel->field22;
        if (parameters->field18 == selectionValue) {
            return status;
        }
        /* A new category resets the shared list selection and window start. */
        parameters->field18 = selectionValue;
        parameters->field1A = 0;
        parameters->field20 = 0;
        break;
    }

    default:
        return status;
    }

    return status;
}

/*
 * Update a month, title or event list and rebuild its rows from slot when needed. Return
 * -1 while waiting, the absolute selection on confirm or the signed cancel value. Only
 * state 6 at full alpha reads the buttons.
 *
 * field5FC selects a row, field5F1 starts the window, field5F4 is its capacity and
 * field5F5 counts all rows. For kind 16 the numbers include month headings. A heading test
 * contributes a step of one, and an event contributes zero.
 */
static s32 func_00298B70(Panel *panel, PanelSlot *slot)
{
    PanelContent *content = panel->content;
    u8 refresh = 0;
    s32 status = -1;
    u16 buttons;
    u8 adjustedSelection;
    /* The signed lookup step is reused across the navigation cases. */
    s32 step;
    u8 adjustedPageSelection;
    u8 adjustedPageStart;

    switch (content->field5F0) {
    case 3:
        /*
         * Both submissions below already request a close. State 3 calls the close routine
         * again and advances to 4.
         */
        func_00052284(panel);
        content->field5F0++;
        break;

    case 6:
        if (panel->field18 != 0xFF) {
            break;
        }

        /* Test the routed action word before considering repeated movement. */
        buttons = D_800C4B28;
        if (buttons & 0x8000) {
            func_00052284(panel);
            /* The selection byte is unsigned. The cancel status below is signed. */
            status = content->field5FC;
            content->field5F0 = 3;
            func_0003fb94(&D_800EB1F0, 3);
        } else if (buttons & 0x4000) {
            func_0003fb94(&D_800EB1F0, 1);
            status = panel->field24;
            if (content->field5FD == 16) {
                /*
                 * Cancelling the dated list sets slot 5's return edges to a horizontal line at
                 * y = 20 if that slot exists.
                 */
                PanelSlot *other = g_cutscene_scene_manager->panel_slots[5];
                if (other != 0) {
                    Panel *linked = other->panel;
                    linked->field4C = 31;
                    linked->field50 = 20;
                    linked->field54 = 289;
                    linked->field58 = 20;
                }
            }
            func_00052284(panel);
            content->field5F0 = 3;
        } else {
            buttons = D_800E8700;
            /* 0x0800 moves up past headings, stopping at the first event. */
            if (buttons & 0x0800) {
                u8 old = content->field5FC;
                u8 selected = old - 1;
                if (old != 0) {
                    content->field5FC = selected;
                    if (content->field5FD == 16) {
                        if (selected == 0) {
                            goto restoreSelection;
                        }
                        content->field5FC -= cutscene_panel_is_event_heading(selected);
                        func_0003fb94(&D_800EB1F0, 2);
                    } else {
                        func_0003fb94(&D_800EB1F0, 2);
                    }
                }

            clampStart:
                selected = content->field5FC;
                refresh = 1;
                if (content->field5F1 >= selected) {
                    /* Follow the selection up. Event 1 can bring heading 0 back into view. */
                    content->field5F1 = selected;
                    if (content->field5FD != 16) {
                        refresh = 1;
                    } else if (content->field5FC == 1) {
                        content->field5F1 = 0;
                        refresh = 1;
                    }
                }
                goto checkRefresh;

            restoreSelection:
                content->field5FC = old;
                goto clampStart;
            } else if (buttons & 0x0400) {
                u8 selected = content->field5FC;
                u8 start, visible;

                /* 0x0400 moves down, taking a second step to skip a heading. */
                if (content->field5F5 != selected + 1) {
                    u8 next = selected + 1;
                    content->field5FC = next;
                    func_0003fb94(&D_800EB1F0, 2);
                    if (content->field5FD == 16) {
                        content->field5FC += cutscene_panel_is_event_heading(content->field5FC);
                    }
                }
                start = content->field5F1;
                visible = content->field5F4;
                /* Scroll past the bottom edge unless already at the last window. */
                if (content->field5FC - (start & 0xFF) >= visible &&
                    content->field5F5 - visible != (start & 0xFF)) {
                    u8 next = start + 1;
                    content->field5F1 = next;
                    if (content->field5FD == 16) {
                        /*
                         * For eight rows, next + 6 is the penultimate line. Unless it is a
                         * heading, scroll once more if a heading precedes the new selection.
                         */
                        if ((s16)cutscene_panel_is_event_heading(next + 6) == 0) {
                            content->field5F1 += cutscene_panel_is_event_heading(content->field5FC - 1);
                        }
                    }
                }
                refresh = 1;
            } else if (buttons & 4) {
                /* 0x0004 scrolls down one row, carrying the cursor if needed. */
                if (content->field5F1 + content->field5F4 < content->field5F5) {
                    u8 selected;
                    u8 start;

                    func_0003fb94(&D_800EB1F0, 2);
                    start = content->field5F1 + 1;
                    selected = content->field5FC;
                    content->field5F1 = start;
                    if (selected < start) {
                        content->field5FC = selected + 1;
                    }
                    if (content->field5FD == 16) {
                        u8 current = content->field5FC;
                        step = (s32)((u32)(u16)cutscene_panel_is_event_heading(current) << 16) >> 16;
                        current = content->field5FC;
                        /*
                         * Skip a heading with the cursor alone near the end. Otherwise shift
                         * the window by the same extra step. This bound uses the selection
                         * plus the visible count.
                         */
                        if (content->field5F5 < current + content->field5F4 + step) {
                            adjustedSelection = current + step;
                            content->field5FC = adjustedSelection;
                        } else {
                            content->field5FC = current + step;
                            content->field5F1 += step;
                        }
                    }
                }
                refresh = 1;
            } else if (buttons & 8) {
                /* 0x0008 shifts the window up and keeps the selection inside its lower edge. */
                if (content->field5F1 != 0) {
                    u8 selected;
                    u8 start;

                    func_0003fb94(&D_800EB1F0, 2);
                    start = content->field5F1 - 1;
                    selected = content->field5FC;
                    content->field5F1 = start;
                    if (selected >= start + content->field5F4) {
                        content->field5FC = selected - 1;
                    }
                    if (content->field5FD == 16) {
                        /*
                         * Protect event 1 from a move onto heading 0 before subtracting any
                         * further heading step.
                         */
                        if (content->field5FC == 0) {
                            content->field5FC++;
                        }
                        step = (s32)((u32)(u16)cutscene_panel_is_event_heading(content->field5FC) << 16) >> 16;
                        if (content->field5F1 != 0) {
                            content->field5F1 -= step;
                        }
                        if (content->field5FC != 0) {
                            content->field5FC -= step;
                        }
                    }
                }
                refresh = 1;
            } else if (buttons & 1) {
                u8 limit = content->field5F5;
                u8 start = content->field5F1;
                u8 visible = content->field5F4;

                /* 0x0001 pages forward. width here is a count of visible rows. */
                s32 total = limit & 0xFF;
                s32 first = start & 0xFF;
                s32 width = visible & 0xFF;

                /*
                 * If another row remains beyond the next page, move a full page. A landing on
                 * a heading moves both the selection and the new start back one row.
                 */
                if (first + width * 2 < total) {
                    u8 next;
                    content->field5F1 = start + visible;
                    next = content->field5F1;
                    if (content->field5FC < next) {
                        content->field5FC = next;
                    }
                    func_0003fb94(&D_800EB1F0, 2);
                    refresh = 1;
                    if (content->field5FD == 16) {
                        step = (s32)((u32)(u16)cutscene_panel_is_event_heading(content->field5FC) << 16) >> 16;
                        adjustedPageSelection = content->field5FC - step;
                        adjustedPageStart = content->field5F1 - step;
                        goto storePage;
                    }
                } else if (first + width < total) {
                    /*
                     * At the final window, pin the start at total minus visible and skip a
                     * heading forward with the cursor alone.
                     */
                    u8 next;
                    content->field5F1 = limit - visible;
                    next = content->field5F1;
                    if (content->field5FC < next) {
                        content->field5FC = next;
                    }
                    func_0003fb94(&D_800EB1F0, 2);
                    refresh = 1;
                    if (content->field5FD == 16) {
                        content->field5FC += cutscene_panel_is_event_heading(content->field5FC);
                    }
                } else {
                    refresh = 1;
                }
            } else if (buttons & 2) {
                /* 0x0002 pages back. First cap the cursor at the new bottom row. */
                u8 start = content->field5F1;
                u8 visible = content->field5F4;
                s32 first = start & 0xFF;
                if (first - visible >= 0) {
                    u8 next;
                    s32 rowCount;
                    content->field5F1 = start - visible;
                    next = content->field5F1;
                    rowCount = content->field5F4;
                    if (content->field5FC >= rowCount + (u8)next) {
                        content->field5FC = next + rowCount - 1;
                    }
                    func_0003fb94(&D_800EB1F0, 2);
                    refresh = 1;
                    if (content->field5FD == 16) {
                        /* A heading moves both values forward one row. */
                        step = (s32)((u32)(u16)cutscene_panel_is_event_heading(content->field5FC) << 16) >> 16;
                        adjustedPageSelection = content->field5FC + step;
                        adjustedPageStart = content->field5F1 + step;
                    /* Both page directions use this pair of byte stores. */
                    storePage:
                        content->field5FC = adjustedPageSelection;
                        content->field5F1 = adjustedPageStart;
                        goto refreshContent;
                    }
                } else {
                    if (first != 0) {
                        s32 rowCount;
                        /*
                         * For a partial page back, fix the start at zero and move only the
                         * cursor off a heading.
                         */
                        content->field5F1 = 0;
                        rowCount = content->field5F4;
                        if (content->field5FC >= rowCount) {
                            content->field5FC = rowCount - 1;
                        }
                        func_0003fb94(&D_800EB1F0, 2);
                        if (content->field5FD == 16) {
                            refresh = 1;
                            if ((s16)cutscene_panel_is_event_heading(content->field5FC) != 1) {
                                goto checkRefresh;
                            }
                            adjustedSelection = content->field5FC - 1;
                            goto storeSelection;
                        }
                    }
                    refresh = 1;
                }
            }
        }
        goto checkRefresh;

    storeSelection:
        content->field5FC = adjustedSelection;
    refreshContent:
        refresh = 1;
    checkRefresh:
        /* Some presses at a boundary also rebuild the unchanged window. */
        if (refresh == 1) {
            switch (content->field5FD) {
            case 6:
                cutscene_panel_format_event_groups(content, content->field5F1, slot);
                break;
            case 11:
                cutscene_panel_copy_list_window(content, content->field5F1, slot);
                break;
            case 16:
                cutscene_panel_format_event_lines(content, content->field5F1, slot);
                break;
            }
        }

        break;
    }
    return status;
}

/* === Subject selection === */

/*
 * Apply the subject panel's signed cancel value and return it. A value of -1 leaves the
 * panel unchanged. Otherwise set the return edges to the collapse point and release grid
 * focus.
 */
static s32 cutscene_panel_commit_selection(Panel *panel)
{
    PanelRect rect;
    s8 selected = panel->field24;
    s32 right, bottom;

    if (selected == -1) {
        return -1;
    }
    panel->field22 = selected;
    /* The position producer selects the same four rectangles as the constructor. */
    switch (g_cutscene_panel_position_state->position) {
    case 0:
        rect.left = 0x9E;
        rect.top = 0x9B;
        rect.right = 0x126;
        rect.bottom = 0xCD;
        break;
    case 1:
        rect.left = 0x1C;
        rect.top = 0x9B;
        rect.right = 0x1C;
        rect.bottom = 0xCD;
        break;
    case 2:
        rect.left = 0x9E;
        rect.top = 0x1D;
        rect.right = 0x126;
        rect.bottom = 0x1D;
        break;
    case 3:
        rect.left = 0x1C;
        rect.top = 0x1D;
        rect.right = 0x1C;
        rect.bottom = 0x1D;
        break;
    }
    right = rect.right;
    bottom = rect.bottom;
    /* Both corners use the same point, regardless of the label panel's width and height. */
    panel->field4C = right;
    panel->field50 = bottom;
    panel->field54 = right;
    panel->field58 = bottom;
    cutscene_panel_set_grid_focus_mode(0);
    return (s8)panel->field22;
}

/*
 * Poll the small subject panel. Return 0 on confirm, the commit result on cancel or a
 * changed candidate, and -1 while waiting. Keys 8 and 10 repeat these tests in
 * cutscene_panel_update_active.
 */
s32 cutscene_panel_poll_subject_selection(struct Panel *panel) {
    PanelPositionState *state = g_cutscene_panel_position_state;
    s32 result = -1;
    /* A zero cursor state commits immediately, even before the alpha check. */
    if (state->field23C == 0) {
        return cutscene_panel_commit_selection(panel);
    }
    /* Each step below 0xDF adds 0x20 and defers the button check to a later call. */
    if (panel->field18 < 0xDF) {
        panel->field18 += 0x20;
        return -1;
    }
    if (D_800E8100 & 0x8000) {
        /* KMC barrier: preserves result vs state register allocation. */
        do {
            result = 0;
        } while (0);
    } else if ((D_800E8100 & 0x4000) || state->field23E != state->field23D) {
        result = cutscene_panel_commit_selection(panel);
    }
    return result;
}

/*
 * For a Panel passed as entry, return 0 only on a press in 0xC000 at full alpha. Otherwise
 * return -1. Key 9 uses the same rule.
 */
int cutscene_panel_poll_confirm_or_cancel(void *entry) {
    Panel *panel = entry;
    int result = -1;

    if (D_800E8100 & 0xC000) {
        result = -(panel->field18 != 0xFF);
    }
    return result;
}

/* === Dated event detail input === */

/*
 * Read the list tail again for key 18. Last page dismissal returns -2. Other paths return
 * -1, including a missing panel or content and the script snapshot action.
 */
static s32 func_002993EC(void)
{
    /* The independent list head has a halfword counter at +0xD0. */
    PanelList *head = g_panel_list;
    Panel *panel;
    PanelContent *content;
    s32 result = -1;

    if (head == 0) {
        return -1;
    }
    if (head->link04 == 0) {
        return -1;
    }
    panel = panel_list_get_tail();
    if (panel == 0) {
        return -1;
    }
    content = panel->content;
    if (content == 0) {
        return -1;
    }

    switch (content->field5F0) {
    case 0:
        if (panel->field18 != 0xFF) {
            break;
        }
        /*
         * With flag 0x04, field5FC counts revealed rows and field5FD is the partial count.
         * The wrapped defaults add one every second list tick and advance a row at 0x3F.
         * Keep the divisor nonzero.
         */
        if ((panel->flags & 4) && content->field5FC < content->field5F4) {
            if (g_panel_list->fieldD0 % content->field5FE == 0) {
                content->field5FD++;
            }
            if (content->field5FD >= content->field5F3) {
                content->field5FD = 0;
                content->field5FC++;
            }
        }
        /* Scrollback takes priority once the reader has advanced beyond the first page. */
        if (content->field5F1 != 0 && (D_800C4B28 & 0x10)) {
            content->field5F0 = 1;
        } else if (content->field5F1 + content->field5F4 < content->field5F5) {
            /* Advance on 0x8000. Reset the reveal row but keep its partial count. */
            if (D_800E8100 & 0x8000) {
                func_0003fb94(&D_800EB1F0, 3);
                content->field5FC = 0;
                content->field5F1 += content->field5F4;
            }
        } else if (content->field5F7 != 0) {
            /* This reader has no case for state 5. */
            content->field5F0 = 5;
        } else {
            u16 buttons = D_800E8100;
            /* Either bit in 0xC000 dismisses the page before the extra action. */
            if (buttons & 0xC000) {
                func_0003fb94(&D_800EB1F0, 1);
                content->field5F0 = 3;
                result = -2;
            } else if ((buttons & 0x2020) && g_cutscene_panel_params->field64 == 1) {
                /*
                 * With field64 set to 1, either bit in 0x2020 can save the script cursor,
                 * title and list positions before continuation 3. Both token 0x814F and
                 * context restoration set this byte. The snapshot omits the detail page
                 * offset.
                 */
                cutscene_script_save_panel_context();
            }
        }
        /* The furthest page start limits scrollback and sets its return position. */
        if (content->field5F2 < content->field5F1) {
            content->field5F2 = content->field5F1;
        }
        return result;

    case 1: {
        u16 buttons;
        s32 oldValue;

        /* Hold 0x10 to scroll through visited text one row at a time. */
        if (!(D_800E79B0 & 0x10)) {
            content->field5F0 = 2;
            break;
        }
        buttons = D_800E8700;
        oldValue = content->field5F1;
        if (buttons & 0x0800) {
            s32 value = oldValue - 1;
            /* The mask clamps oldValue minus one at zero. */
            content->field5F1 = value & (~value >> 31);
        } else if (buttons & 0x0400) {
            s32 value;
            if (content->field5F2 < oldValue + 1) {
                value = oldValue;
            } else {
                /* Retain the byte-width input for the second increment in KMC output. */
                value = (u8)oldValue + 1;
            }
            content->field5F1 = value;
        }
        if (oldValue != content->field5F1) {
            func_0003fb94(&D_800EB1F0, 2);
        }
        return result;
    }

    case 2:
        /* On release, return one row per odd tick unless scrollback resumes. */
        if (D_800C4B28 & 0x10) {
            content->field5F0 = 1;
            break;
        }
        if (content->field5F1 < content->field5F2) {
            if (g_panel_list->fieldD0 & 1) {
                func_0003fb94(&D_800EB1F0, 2);
                content->field5F1++;
            }
            break;
        }
        /* This exit places the zero store in the likely branch's delay slot. */
        content->field5F0 = 0;
        break;

    case 3:
        /* Start closing and leave the reader in state 4. */
        func_00052284(panel);
        content->field5F0++;
        break;
    }

    return result;
}

/* === Active panel and slot lifetime === */

/*
 * Update the first slot whose full key matches the active content. Equal keys favor the
 * lower slot index. The scene runs the script before this update, so its status query
 * reads the previous result.
 */
void cutscene_panel_update_active(void)
{
    Panel *panel;
    u8 slot;
    PanelContent *content;
    PanelSlot *record;
    s32 result;

    panel = panel_list_get_tail();
    if (panel == 0) {
        return;
    }

    g_panel_list->fieldD2 = 0;
    /* If the tail has bit 0x04 in field16, use the last panel with high byte 0x01 instead. */
    if (panel->field16 & 4) {
        panel = func_0005526c(0x100);
    }
    slot = 0;
    do {
        PanelSlot *found = g_cutscene_scene_manager->panel_slots[slot];
        if (found != 0 && (content = panel->content) != 0) {
            record = found;
            if (content->key != record->key) {
                ++slot;
                continue;
            }
            /* Only after matching the full key does the low byte choose a handler. */
            switch ((u8)content->key) {
            case 4:
                /* Presets 6, 11 and 19 through 22 set this byte to 0x80. */
                g_cutscene_panel_params->field65 = 0;
                record->status = func_00298948(panel);
                break;
            case 6: {
                PanelParameters *params;
                record->status = func_00298B70(panel, g_cutscene_scene_manager->panel_slots[slot]);
                content = panel->content;
                params = g_cutscene_panel_params;
                /* Save the group and first row even while waiting. */
                params->field1A = content->field5FC;
                params->field20 = content->field5F1;
                break;
            }
            case 11: {
                PanelParameters *params;
                record->status = func_00298B70(panel, g_cutscene_scene_manager->panel_slots[slot]);
                content = panel->content;
                /* Recover the source row for preset 12 on every update. */
                g_cutscene_panel_params->field67 = ((u8 *)record->field10)[content->field5FC];
                params = g_cutscene_panel_params;
                params->field1A = content->field5FC;
                params->field20 = content->field5F1;
                /* Copy 63 bytes into a cleared 64 byte title buffer. */
                bzero(params->field24, sizeof(params->field24));
                memcpy_aligned(g_cutscene_panel_params->field24, ((const u8 **)record->field04)[content->field5FC], 0x3F);
                break;
            }
            case 8:
            case 10: {
                PanelPositionState *state = g_cutscene_panel_position_state;
                s32 status = -1;
                /*
                 * Mirror cutscene_panel_poll_subject_selection. With an active cursor and
                 * sufficient alpha, confirm wins over cancel and a changed candidate.
                 */
                if (state->field23C == 0) {
                    record->status = cutscene_panel_commit_selection(panel);
                } else {
                    s16 position = panel->field18;
                    if (position < 0xDF) {
                        panel->field18 = position + 0x20;
                        result = -1;
                    } else {
                        u16 buttons = D_800E8100;
                        if (buttons & 0x8000) {
                            status = 0;
                        } else if ((buttons & 0x4000) || state->field23E != state->field23D) {
                            status = cutscene_panel_commit_selection(panel);
                        }
                        result = status;
                    }
                    record->status = result;
                }
                break;
            }
            case 9: {
                s32 status = -1;
                /* Details require full alpha. The labels accept 0xDF or more. */
                if (D_800E8100 & 0xC000) {
                    status = -(panel->field18 != 0xFF);
                }
                record->status = status;
                break;
            }
            case 16: {
                PanelParameters *params;
                record->status = func_00298B70(panel, g_cutscene_scene_manager->panel_slots[slot]);
                content = panel->content;
                params = g_cutscene_panel_params;
                /*
                 * Always preserve the line and window for preset 23. Only confirmation
                 * updates the title for preset 17 using the timestamp's event ID.
                 */
                params->field1C = content->field5FC;
                params->field22 = content->field5F1;
                if (record->status >= 0) {
                    u8 index = cutscene_panel_get_event_timestamp((u8)cutscene_panel_event_index_for_line(content->field5FC))->unk00[0];
                    bzero(g_cutscene_panel_params->field24, sizeof(params->field24));
                    memcpy_aligned(g_cutscene_panel_params->field24, ((const u8 **)record->field04)[index], 0x3F);
                }
                break;
            }
            case 18:
                /* Update only for a live, unnested script without a pending snapshot. */
                if (D_8018F1A4 == 0 && (u8)cutscene_script_is_missing_or_nested() != 1) {
                    record->status = func_002993EC();
                }
                break;
            /* These display panels keep the stored status. */
            case 5:
            case 13:
            case 14:
            case 15:
            case 17:
            case 24:
                break;
            default:
                /* Key 7 choices and key 12 details use this generic path. */
                result = panel_list_update_input();
                record->status = result;
                break;
            }
            /* Advance panel motion once after the first slot match. */
            func_0005a0f4();
            break;
        }
        ++slot;
    } while (slot < 14);
    g_panel_list->fieldD2 = 1;
}

/*
 * Draw the panel list after the same active key lookup used for input. Only the active
 * month, title or event list gets the extra scrollbar pass.
 */
void cutscene_panel_draw_active(void)
{
    Panel *panel = panel_list_get_tail();
    u8 slot;

    if (panel == 0) {
        return;
    }
    g_panel_list->fieldD2 = 0;
    if (panel->field16 & 4) {
        panel = func_0005526c(0x100);
    }

    for (slot = 0; slot < 14; ++slot) {
        PanelSlot *record = g_cutscene_scene_manager->panel_slots[slot];
        u32 contentOrKey;

        /* KMC reuses one register for the content pointer and its key. */
        if (record != 0 && (contentOrKey = (u32)panel->content) != 0 &&
            (contentOrKey = ((PanelContent *)contentOrKey)->key) == (u32)record->key) {
            BootFrameBuffers *graphics = g_active_frame_buffers;
            u16 matrixCount = gCardMatrixCount;
            u16 vertexCount;
            u16 preset;

            /* Pass matrix and vertex positions to panel_list_draw as element counts. */
            gCardMatrixCount = matrixCount + (D_801969B0 - (((DispatchMatrix *)graphics->matrix_slots) + matrixCount));
            vertexCount = D_800E79E0;
            D_800E79E0 = vertexCount + (D_80197178 - (((CombatDrawVertex *)graphics->slot4) + vertexCount));

            preset = contentOrKey & 0xFF;
            panel_list_draw();
            {
                BootFrameBuffers *current = g_active_frame_buffers;
                /* Rebuild both cursors from the counts left by the draw pass. */
                D_801969B0 = ((DispatchMatrix *)current->matrix_slots) + gCardMatrixCount;
                D_80197178 = ((CombatDrawVertex *)current->slot4) + D_800E79E0;
            }

            if (((preset == 6) | (preset == 11)) || preset == 16) {
                /* Limit the scrollbar search to ten nodes, independent of slot count. */
                s32 count = 0;
                Panel *node = g_panel_list->link04;
            nextPanel:
                if (node != 0) {
                    if (node == panel) {
                        cutscene_panel_draw_scrollbar(node);
                    }
                    node = node->link04;
                    if (++count < 10) {
                        goto nextPanel;
                    }
                }
            }
            break;
        }
    }
    g_panel_list->fieldD2 = 1;
}

/*
 * For a live slot, use the low byte of mode to choose a close transition (zero) or
 * immediate destruction (nonzero). Skip results below -4 and content already in state 3.
 * The slot record is freed separately.
 */
void cutscene_panel_close_or_destroy(u8 slot, s32 mode)
{
    PanelSlot *record = g_cutscene_scene_manager->panel_slots[slot];
    if (record != 0) {
        Panel *panel = record->panel;
        /* The status query returns -6 when no live content has the slot's key. */
        if (cutscene_panel_get_status(slot) >= -4) {
            /* Both modes update the content captured before the transition call. */
            PanelContent *content = panel->content;
            if (content->field5F0 != 3) {
                if ((u8)mode == 0) {
                    func_00052284(panel);
                } else {
                    panel_destroy(panel);
                }
                /* panel_destroy has already freed content on the nonzero path. */
                content->field5F0 = 3;
            }
        }
    }
}

static const u32 s_panel_tail[3] = { 0 };
