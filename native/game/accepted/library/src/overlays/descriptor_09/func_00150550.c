#include "game/ovl09_draw.h"
#include "game/cutscene_panels.h"
#include "game/character_display_records.h"
#include "game/character_record.h"
#include "game/display_list_cursor.h"

extern s32 D_80214E90;
extern u8 D_8018F481;
extern u8 D_80197208[];
extern u16 D_80195578[];
extern u8 D_80195592[];
extern u8 D_80195593[];
extern u8 D_801E8564[];
extern u8 D_801EC740[];
extern u8 D_801EC760[];
extern u8 D_802107D0[];
extern u8 D_802109D8[];
extern u8 D_80212560[];
extern u8 D_80213648[];

u32 func_0014F300(s32 source_word);
void func_000523b4(s32 fade);
void func_0004ef34(void *text, s32 x, s32 y);
void func_0015394C(void);
void func_00151F40(s32 x, s32 y, s32 tile);
void func_001518FC(u8 movement_type, s32 x, s32 y);
void func_001520E0(void *palette, void *image, u16 width, u16 height, u16 mode);

/* RDP coordinates are 10.2 fixed point. Negative wrapped coordinates clip to zero. */
#define RECT_COORD(coordinate) \
    (((u32)(coordinate) << 2) & ((u32)((s32)~(s16)((u32)(coordinate) << 2) >> 31)) & 0xFFC)

/* Draw the selected squad summary, including its fatigue and status markers. */
void func_00150550(Panel *panel, s32 panel_slot) {
    void *label;
    s16 split_wrapped_left_x;
    s16 marker_wrapped_left_x;
    s16 fatigue_wrapped_left_x;
    MapUnit **unit_slot;
    MapUnit *unit;
    s32 marker_texture_s;
    s32 fatigue_texture_t;
    s32 split_texture_t;
    s32 group_offset;
    s32 squad_index;
    s32 x;
    s32 y;
    s32 marker_count;
    s32 fatigue_unfilled;
    s32 marker_y;
    s32 capacity;
    s32 split_x_offset;
    s32 marker_y_offset;
    s32 member_offset;
    s32 fatigue_x_offset;
    s32 marker_x_offset;
    s32 fatigue_origin_s_word;
    s32 split_origin_s_word;
    s32 marker_command_word;
    s32 label_x;
    u8 marker_tile;
    s32 fatigue_texture_row;
    s32 marker_index;
    s32 marker_x;
    s32 marker_fixed_right_x;
    s32 marker_wrapped_right_x;
    u8 *member_index_cursor;
    u32 member_index;
    u32 member_fatigue;
    u8 marker_value;
    u32 max_fatigue;
    s32 most_fatigued_index;
    u8 *members_end;
    CombatDrawCommand *fatigue_origin;
    CombatDrawCommand *fatigue_split_origin;
    CombatDrawCommand *marker_origin;
    CombatDrawCommand *special_tile_setup;
    s16 *fade_base;
    CombatDrawCommand *fatigue_setup;
    CombatDrawCommand *marker_setup;
    u32 texture_control;
    u32 texture_load_extent;
    u32 texture_render_tile;
    u32 texture_size;
    CombatDrawCommand *fatigue_sync;
    CombatDrawCommand *marker_sync;

    u32 fade_byte_offset = (u32)panel_slot * sizeof(s16);

    fade_base = (s16 *)(fade_byte_offset + (u32)panel);
    if (fade_base[12] != 0) {
        squad_index = D_80214E90;
        x = panel->field2C;
        y = panel->field30;
        capacity = func_0014F300((u8)squad_index);
        {
            u32 unit_slots_address = (u32)g_map_unit_ptrs;
            u32 unit_slot_offset = (u32)squad_index * sizeof(*unit_slot);

            unit_slot_offset += unit_slots_address;
            unit_slot = (MapUnit **)unit_slot_offset;
        }
        unit = *unit_slot;
        {
            CombatDrawCommand *initial_sync = gTitleCardDisplayListCursor;
            s32 fade_value;

            initial_sync->first = 0xE7000000;
            initial_sync->second = 0;
            fade_value = fade_base[12];
            /* KMC barrier: preserves cursor store scheduling before fade call. */
            do {
                gTitleCardDisplayListCursor = initial_sync + 1;
            } while (0);
            marker_count = capacity & 0xFFFF;
            func_000523b4(fade_value);
        }
        if ((D_8018F481 == 0x26) & (squad_index == 30)
            && !((*unit_slot)->flags & 0x01000000)) {
            label = D_801E8564;
        } else {
            label = g_scenario_character_records[D_801971F2[squad_index].members[0]].name;
        }
        label_x = x + 0x2A;
        func_0004ef34(label, label_x, y + 4);
        func_0015394C();
        func_00151F40(x + 4, y + 8, 5);
        group_offset = squad_index * sizeof(DisplayGroupRecord);
        func_001518FC((u8)(D_80197208[group_offset] - 1), x + 0xED, y + 6);
        most_fatigued_index = 0xFF;
        max_fatigue = 0;
        member_index_cursor = (u8 *)D_801971F2 + group_offset;
        members_end = member_index_cursor + 5;
        do {
            member_index = *member_index_cursor;
            if ((member_index == 0) | (member_index >= 100)) {
                continue;
            }
            member_offset = member_index * sizeof(CharacterRecord);
            if (*(u16 *)((u8 *)D_80195578 + member_offset) == 0) {
                continue;
            }
            if (D_80195593[member_offset] & 4) {
                continue;
            }
            member_fatigue = D_80195592[member_offset];
            if (max_fatigue < member_fatigue) {
                max_fatigue = member_fatigue;
                most_fatigued_index = member_index;
            }
        } while ((s32)++member_index_cursor < (s32)members_end);
        fatigue_setup = gTitleCardDisplayListCursor;
        gTitleCardDisplayListCursor = fatigue_setup + 1;
        fatigue_setup[0].first = 0xE7000000;
        fatigue_setup[0].second = 0;
        gTitleCardDisplayListCursor = fatigue_setup + 2;
        fatigue_setup[1].first = 0xE3001001;
        fatigue_setup[1].second = 0x8000;
        gTitleCardDisplayListCursor = fatigue_setup + 3;
        fatigue_setup[2].first = 0xFD100000;
        fatigue_setup[2].second = (u32)D_801EC740;
        gTitleCardDisplayListCursor = fatigue_setup + 4;
        fatigue_setup[3].first = 0xE8000000;
        fatigue_setup[3].second = 0;
        gTitleCardDisplayListCursor = fatigue_setup + 5;
        fatigue_setup[4].first = 0xF5000100;
        fatigue_setup[4].second = 0x07000000;
        gTitleCardDisplayListCursor = fatigue_setup + 6;
        fatigue_setup[5].first = 0xE6000000;
        fatigue_setup[5].second = 0;
        gTitleCardDisplayListCursor = fatigue_setup + 7;
        fatigue_setup[6].first = 0xF0000000;
        fatigue_setup[6].second = 0x0703C000;
        gTitleCardDisplayListCursor = fatigue_setup + 8;
        fatigue_setup[7].first = 0xE7000000;
        fatigue_setup[7].second = 0;
        gTitleCardDisplayListCursor = fatigue_setup + 9;
        fatigue_setup[8].first = 0xFD500000;
        fatigue_setup[8].second = (u32)D_801EC760;
        gTitleCardDisplayListCursor = fatigue_setup + 10;
        fatigue_setup[9].first = 0xF5500000;
        fatigue_setup[9].second = 0x07018060;
        gTitleCardDisplayListCursor = fatigue_setup + 11;
        fatigue_setup[10].first = 0xE6000000;
        fatigue_setup[10].second = 0;
        gTitleCardDisplayListCursor = fatigue_setup + 12;
        fatigue_setup[11].first = 0xF3000000;
        fatigue_setup[11].second = 0x071FF200;
        gTitleCardDisplayListCursor = fatigue_setup + 13;
        fatigue_setup[12].first = 0xE7000000;
        fatigue_setup[12].second = 0;
        gTitleCardDisplayListCursor = fatigue_setup + 14;
        fatigue_setup[13].first = 0xF5480800;
        fatigue_setup[13].second = 0x18060;
        g_display_list_cursor = fatigue_setup + 15;
        fatigue_setup[14].first = 0xF2000000;
        fatigue_setup[14].second = 0x7C07C;
        if (most_fatigued_index < 100) {
            s32 selected_fatigue = g_scenario_character_records[most_fatigued_index].fatigue;

            fatigue_texture_row = 0;
            if ((float)selected_fatigue / 100.0f >= 0.7f) {
                fatigue_texture_row = 0x10;
            }
            {
                CombatDrawCommand *sync;
                CombatDrawCommand *rectangle;
                s32 top_x;
                s32 right_x;
                s32 bottom_y;
                u32 lower_right_x;
                u32 lower_right_y;
                u32 upper_left_x;
                u32 upper_left;

                fatigue_unfilled = (selected_fatigue * 16) / 100;
                fatigue_unfilled = 16 - fatigue_unfilled;
                sync = g_display_list_cursor++;
                sync->first = 0xE7000000;
                sync->second = 0;

                rectangle = g_display_list_cursor++;
                right_x = x + 0xAD;
                lower_right_x = RECT_COORD(right_x) << 12;
                bottom_y = y + 0x13;
                lower_right_y = RECT_COORD(bottom_y) | 0xE4000000u;
                rectangle->first = lower_right_x | lower_right_y;

                top_x = x + 0x9D;
                fatigue_wrapped_left_x = (s16)((u32)top_x << 2);
                upper_left_x = RECT_COORD(top_x) << 12;
                upper_left = upper_left_x | RECT_COORD(y + 3);
                rectangle->second = upper_left;
                fatigue_origin = g_display_list_cursor++;
                fatigue_origin->first = 0xE1000000u;
            }
            fatigue_texture_t = fatigue_texture_row << 5;
            if (fatigue_wrapped_left_x < 0) {
                fatigue_x_offset = fatigue_wrapped_left_x * 8;
                fatigue_origin_s_word = (u32)(0 - (fatigue_x_offset & (0 - (fatigue_x_offset < 1)))) << 16;
            } else {
                fatigue_origin_s_word = 0;
            }
            {
                s32 texture_y = y + 3;
                u32 *origin_word = &fatigue_origin->second;

                if ((s32)((u32)texture_y << 2) < 0) {
                    s32 offset = (s32)((u32)texture_y << 18) >> 13;
                    u16 clipped_t;
                    s32 nonpositive = offset < 1;

                    nonpositive = -nonpositive;
                    offset &= nonpositive;
                    clipped_t = fatigue_texture_t - offset;
                    *origin_word = fatigue_origin_s_word | clipped_t;
                } else {
                    *origin_word = fatigue_origin_s_word | fatigue_texture_t;
                }
            }
            {
                CombatDrawCommand *step;
                CombatDrawCommand *first_sync;
                CombatDrawCommand *second_sync;
                CombatDrawCommand *rectangle;
                s32 top_x;
                s32 right_x;
                s32 bottom_y;
                s32 top_y;
                s32 top_y_delta;
                u32 lower_right_x;
                u32 lower_right_y;
                u32 upper_left_x;
                u32 upper_left;

                step = g_display_list_cursor++;
                step->first = 0xF1000000;
                step->second = 0x04000400;
                first_sync = g_display_list_cursor++;
                first_sync->first = 0xE7000000;
                first_sync->second = 0;
                second_sync = g_display_list_cursor++;
                second_sync->first = 0xE7000000;
                second_sync->second = 0;

                rectangle = g_display_list_cursor++;
                right_x = x + 0xAD;
                lower_right_x = RECT_COORD(right_x) << 12;
                bottom_y = y + 0x13;
                lower_right_y = RECT_COORD(bottom_y) | 0xE4000000u;
                rectangle->first = lower_right_x | lower_right_y;

                top_x = x + 0x9D;
                split_wrapped_left_x = (s16)((u32)top_x << 2);
                upper_left_x = RECT_COORD(top_x) << 12;
                top_y_delta = fatigue_unfilled + 3;
                top_y = y;
                top_y += top_y_delta;
                upper_left = upper_left_x | RECT_COORD(top_y);
                rectangle->second = upper_left;
                fatigue_split_origin = g_display_list_cursor++;
                fatigue_split_origin->first = 0xE1000000u;
            }
            split_texture_t = (fatigue_unfilled + fatigue_texture_row) << 5;
            if (split_wrapped_left_x < 0) {
                split_x_offset = split_wrapped_left_x * 8;
                split_origin_s_word = (u32)(0x200 - (split_x_offset & (0 - (split_x_offset < 1)))) << 16;
            } else {
                split_origin_s_word = 0x02000000;
            }
            {
                s32 texture_y;
                s32 texture_y_delta;
                u32 *origin_word = &fatigue_split_origin->second;

                texture_y_delta = fatigue_unfilled + 3;
                texture_y = y;
                texture_y += texture_y_delta;

                if ((s32)((u32)texture_y << 2) < 0) {
                    s32 offset = (s32)((u32)texture_y << 18) >> 13;
                    u16 clipped_t;
                    s32 nonpositive = offset < 1;

                    nonpositive = -nonpositive;
                    offset &= nonpositive;
                    clipped_t = split_texture_t - offset;
                    *origin_word = split_origin_s_word | clipped_t;
                } else {
                    *origin_word = split_origin_s_word | (u16)split_texture_t;
                }
            }
            fatigue_sync = gTitleCardDisplayListCursor;
            gTitleCardDisplayListCursor = fatigue_sync + 1;
            fatigue_sync[0].first = 0xF1000000;
            gTitleCardDisplayListCursor = fatigue_sync + 2;
            fatigue_sync[0].second = 0x04000400;
            fatigue_sync[1].first = 0xE7000000;
            fatigue_sync[1].second = 0;
        } else {
            func_00151F40(x + 0x9D, y + 3, 0x52);
        }
        special_tile_setup = gTitleCardDisplayListCursor;
        special_tile_setup[0].first = 0xE7000000;
        special_tile_setup[0].second = 0;
        gTitleCardDisplayListCursor = special_tile_setup + 1;
        if (unit->flags & 0x40) {
            gTitleCardDisplayListCursor = special_tile_setup + 2;
            special_tile_setup[1].first = 0xDE000000;
            special_tile_setup[1].second = (u32)D_80213648;
            func_001520E0(D_802109D8, D_802107D0, 0x40, 0x10, 2);
            func_00151F40(x + 0x89, y + 4, 0x16);
        }
        texture_control = 0xE3001001;
        texture_load_extent = 0x070FF100;
        texture_render_tile = 0xF5101000;
        texture_size = 0x7C01C;
        marker_setup = gTitleCardDisplayListCursor;
        marker_x = x + 0xB2;
        marker_index = 0;
        gTitleCardDisplayListCursor = marker_setup + 1;
        marker_setup[0].first = 0xE7000000;
        marker_setup[0].second = 0;
        gTitleCardDisplayListCursor = marker_setup + 2;
        marker_setup[1].first = texture_control;
        marker_setup[1].second = 0;
        gTitleCardDisplayListCursor = marker_setup + 3;
        marker_setup[2].first = 0xFD100000;
        marker_setup[2].second = (u32)D_80212560;
        gTitleCardDisplayListCursor = marker_setup + 4;
        marker_setup[3].first = 0xF5100000;
        marker_setup[3].second = 0x07000000;
        gTitleCardDisplayListCursor = marker_setup + 5;
        marker_setup[4].first = 0xE6000000;
        marker_setup[4].second = 0;
        gTitleCardDisplayListCursor = marker_setup + 6;
        marker_setup[5].first = 0xF3000000;
        marker_setup[5].second = texture_load_extent;
        gTitleCardDisplayListCursor = marker_setup + 7;
        marker_setup[6].first = 0xE7000000;
        marker_setup[6].second = 0;
        gTitleCardDisplayListCursor = marker_setup + 8;
        marker_setup[7].first = texture_render_tile;
        marker_setup[7].second = 0;
        gTitleCardDisplayListCursor = marker_setup + 9;
        marker_setup[8].first = 0xF2000000;
        marker_setup[8].second = texture_size;
        if (marker_index < marker_count) {
            u32 edge_column = 0;
            u32 wrapped_right;
            u32 fixed_right;
            u32 pipe_sync_word = 0xE7000000;

            /* Advance the two right-edge representations alongside the item index. */
            wrapped_right = ((u32)marker_x << 18) + 0x200000;
            fixed_right = (u32)marker_x * 4 + 0x20;
            do {
                marker_fixed_right_x = fixed_right + edge_column * (5 << 2);
                marker_wrapped_right_x = wrapped_right + edge_column * (5 << 18);
                {
                    s32 row_offset = (marker_index % 2) * 8 - 12;
                    const u8 *items = D_801971F2[squad_index].items;

                    marker_value = items[marker_index];
                    marker_y = y - row_offset;
                }
                if (marker_value == 0) {
                    marker_tile = 3;
                } else if (marker_value <= 3U) {
                    marker_tile = 0;
                } else if (marker_value < 6U) {
                    marker_tile = 1;
                } else {
                    marker_tile = 2;
                }
                {
                    CombatDrawCommand *pipe_sync;
                    CombatDrawCommand *rectangle;
                    CombatDrawCommand *after_origin;
                    CombatDrawCommand *prepared_origin;
                    u32 lower_right_x;
                    u32 lower_right_y;
                    u32 upper_left_x;
                    u32 upper_left;

                    pipe_sync = gTitleCardDisplayListCursor;
                    lower_right_x = (marker_fixed_right_x & ((s32)~(marker_wrapped_right_x >> 16) >> 31) & 0xFFF) << 12;
                    rectangle = pipe_sync + 1;
                    prepared_origin = pipe_sync + 2;
                    g_display_list_cursor = rectangle;
                    /* KMC barrier: preserves lower-right coordinate store scheduling. */
                    do {
                        lower_right_y = RECT_COORD(marker_y + 8) | 0xE4000000u;
                        rectangle->first = lower_right_x | lower_right_y;
                    } while (0);

                    marker_wrapped_left_x = (s16)((u32)marker_x << 2);
                    upper_left_x = (((u32)marker_x << 2) & (u32)((s32)~marker_wrapped_left_x >> 31) & 0xFFC) << 12;
                    upper_left = upper_left_x | RECT_COORD(marker_y);
                    after_origin = pipe_sync + 3;
                    /* KMC barrier: preserves cursor updates and packet write scheduling. */
                    do {
                        g_display_list_cursor = prepared_origin;
                        gTitleCardDisplayListCursor = after_origin;
                        rectangle->second = upper_left;
                        marker_origin = prepared_origin;
                        marker_texture_s = marker_tile << 8;
                        pipe_sync->first = pipe_sync_word;
                        pipe_sync->second = 0;
                        marker_origin->first = 0xE1000000;
                    } while (0);
                }
                if (marker_wrapped_left_x < 0) {
                    marker_x_offset = marker_wrapped_left_x * 8;
                    marker_command_word = (u32)(marker_texture_s - (marker_x_offset & (0 - (marker_x_offset < 1)))) << 16;
                } else {
                    marker_command_word = (u32)(u16)marker_texture_s << 16;
                }
                marker_origin[0].second = marker_command_word;
                if ((s32)((u32)marker_y << 2) < 0) {
                    marker_y_offset = (s32)((u32)marker_y << 18) >> 13;
                    marker_origin[0].second = (s32) (marker_command_word | ((0 - (marker_y_offset & (0 - (marker_y_offset < 1)))) & 0xFFFF));
                }
                marker_command_word = 0x04000400;
                ++edge_column;
                marker_sync = gTitleCardDisplayListCursor;
                marker_x += 5;
                gTitleCardDisplayListCursor = marker_sync + 1;
                marker_sync[0].first = 0xF1000000;
                gTitleCardDisplayListCursor = marker_sync + 2;
                gTitleCardDisplayListCursor = marker_sync + 3;
                marker_sync[0].second = marker_command_word;
                marker_sync[1].first = pipe_sync_word;
                marker_sync[1].second = 0;
                marker_sync[2].first = pipe_sync_word;
                marker_sync[2].second = 0;
            } while (++marker_index < marker_count);
        }
    }
}
