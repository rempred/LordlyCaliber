#include "common/types.h"
#include "game/map_unit.h"
#include "game/army_records.h"
#include "game/character_record.h"

#include "game/chapter_card.h"

#define EMIT_TEXTURE_COMMAND(packet, slot, first_word, second_word) { \
    gTitleCardDisplayListCursor = (CombatDrawCommand *)((packet) + (slot) + 1); \
    (packet)[slot].first = (first_word); \
    (packet)[slot].second = (second_word); \
}

typedef struct SquadScreenState {
    void *texture_base;
    void *icon_texture_base;
    void *alternate_texture_base;
    SquadRecord *first_squad;
    SquadRecord *second_squad;
    u8 first_formation_flags[15];
    u8 second_formation_flags[15];
    u8 first_vertical_offsets[24];
    u8 second_vertical_offsets[24];
    u8 field_62[0x30];
    u8 first_offset_direction;
    u8 second_offset_direction;
    void *texture_address;
    void *value_texture_address;
} SquadScreenState;

typedef struct FormationOrigin {
    s32 x;
    s32 y;
} FormationOrigin;

extern u8 D_8018ECE4[][6];

typedef struct FormationPositionOrder {
    u8 positions[9];
} FormationPositionOrder;

extern const CombatDrawCommand D_801ED650[];
extern s32 D_801F0B94, D_801F0B98;
extern volatile s32 D_801F0B78, D_801F0B7C;
extern s32 D_801F0B9C, D_801F0D7C;
extern s32 D_801F3678, D_801F3684;
extern u8 D_801F39B0[], D_801ED5D0[], D_801F3A10[];
extern u8 D_80212518[], D_80212410[];
extern const FormationPositionOrder D_801F02B8;
extern u8 D_801F0B84[];
extern u8 D_801F3998[];
extern SquadScreenState *D_801ED5C0;
extern s32 D_801ED5B0;
extern s32 D_801ED5B4;
extern void *D_801ED5B8;
extern void *D_801ED5BC;
extern s32 D_801ED5C4;
extern s32 D_801ED5C8;
extern s32 D_801F0DE0;
extern u8 D_801F3A48;
extern s32 D_8021B508;
extern u8 D_8021B4F0[], D_8021B330[];
extern u8 D_80191010[], D_80195480[];
extern u16 g_player_soldier_hp_table[], D_8019532C[], D_801953F2;
/* Same flag layout as the accepted character display table. */
extern void *D_801F0BCC;
extern void func_00023780(void *destination, u32 bytes);
#include "game/member_sprite_count.h"
extern u8 D_8016DE1C(s32 primary_class_id, s32 secondary_class_id);
extern s32 func_00043e18(s32 primary_class_id, s32 secondary_class_id);
extern s32 func_0005c110(s32 flag);
extern void func_001356A0(s32 x0, s32 y0, s32 x1, s32 y1, s32 s, s32 t);
extern void func_00136738(s32 x, s32 y, s32 value, s32 limit);
extern void func_00136970(s32 x, s32 y, s32 value, s32 format);

/* Emit the complete palette selected for one special member sprite. */
static __inline__ void emit_special_member_palette(SquadScreenState *screen,
        s32 member_id, u32 variant,
        u32 palette_tile_opcode, u32 palette_load_opcode, u32 palette_image_word)
{
    union { s32 selected; CombatDrawCommand *packet; } phase;
    s32 address;
    phase.selected = 0;
    if (variant != 0) {
        phase.selected = (D_80195480[member_id] >> 2) & 1;
    } else if (D_80191010[member_id] & 4) {
        phase.selected = 1;
    }
    /* KMC barrier: preserves palette packet register and scheduling codegen. */
    do {
        if (phase.selected & 0xFF) {
            phase.packet = gTitleCardDisplayListCursor;
            address = (s32)(u32)D_801ED5BC;
            gTitleCardDisplayListCursor = (CombatDrawCommand *)(phase.packet + 1);
            phase.packet->first = palette_image_word;
            if (variant != 0) {
                address += 0x200;
            }
        } else {
            phase.packet = *(CombatDrawCommand * *)&gTitleCardDisplayListCursor;
            *(CombatDrawCommand * *)&gTitleCardDisplayListCursor = (CombatDrawCommand *)(phase.packet + 1);
            phase.packet->first = palette_image_word;
            address = (s32)(u32)screen->texture_base;
            if (variant == 0) {
                address += 0x200;
            }
        }
        phase.packet->second = address;
        phase.packet[1].first = 0xE8000000;
        phase.packet[1].second = 0;
        phase.packet[2].first = (palette_tile_opcode << 24) | 0x100U;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(phase.packet + 2);
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(phase.packet + 3);
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(phase.packet + 4);
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(phase.packet + 5);
        phase.packet[3].second = 0;
        phase.packet[4].second = 0x073FC000;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(phase.packet + 6);
        phase.packet[5].second = 0;
        phase.packet[2].second = 0x07000000;
        phase.packet[3].first = 0xE6000000;
        phase.packet[4].first = palette_load_opcode;
        phase.packet[5].first = 0xE7000000;
    } while (0);
}

/* Project one marker top, including its observed vertical adjustment. */
static __inline__ s32 selection_marker_left(s32 origin_x, s32 column,
        s32 row, s32 layer_pixels)
{
    return origin_x - column * 19 + row * 10 + layer_pixels;
}

static __inline__ s32 selection_marker_top(s32 origin_y, s32 column,
        s32 row, s32 layer_pixels)
{
    s32 y;
    s32 adjustment;
    y = origin_y + column * 6;
    y -= 2;
    adjustment = row << 4;
    adjustment -= row;
    y += adjustment;
    y += layer_pixels;
    y -= 0x18;
    adjustment = D_801F3A48 & 0xF;
    return y - adjustment;
}

/* Keep the within-layer position separate from its row projection.
 * KMC retains a quotient-preservation copy when %9 is assigned directly to
 * the reused row scratch; this inline result avoids that extra instruction. */
static __inline__ s32 selection_position_in_layer(s32 position)
{
    return position % 9;
}

/* Draw the selected squads, their formation cells, and member values. */
void func_00136C38(s32 first_squad_index, s32 second_squad_index)
{
    FormationPositionOrder position_order;
    SquadScreenState *screen;
    SquadRecord *squad;
    u32 squad_variant;
    const FormationOrigin *formation_origin;
    s32 *comparison_slot;
    s32 *squad_index;
    const s32 *side_alpha;
    u8 *vertical_offsets;
    u8 *formation_flags;
    u8 *offset_direction;
    s32 formation_pool_offset;
    s32 *side_selection_slot;
    u32 value_palette_address;
    u32 value_texture_address;
    s32 value_column;
    s32 value_column_x;
    s32 leading_row;
    s32 leader_marker_row;
    SquadRecord *second_squad;
    s32 base_layer_index;
    s32 base_row;
    s32 base_selected_slot;
    s32 formation_row;
    s32 formation_selected_slot;
    s32 position_column;
    s32 position_column_group;
    s32 leading_column;
    s32 value_row;
    s32 leader_marker_layer_offset;
    s32 base_column;
    s32 base_selector_mode;
    s32 formation_column;
    s32 formation_selector_mode;
    s32 position_within_layer;
    s32 position_row;
    s32 leading_layer_offset;
    s32 value_layer_offset;
    s32 leader_marker_x;
    s32 leading_marker_x;
    s32 second_selection_slot;
    s32 base_layer_offset;
    s32 base_marker_x;
    s32 formation_layer_offset;
    s32 formation_marker_x;
    s32 layer_offset;
    void **special_texture_base_field;
    s32 leader_marker_y;
    s32 marker_top;
    s32 position_layer;
    s32 secondary_class_argument;
    u8 unit_size;
    s32 member_value;
    s32 formation_y;
    s32 value_y;
    s32 value_x;
    s32 value_origin_x;
    s32 display_pool_variant;
    s32 formation_x;
    s32 grid_origin_x;
    s32 leading_palette_width;
    s32 palette_bank;
    s32 raw_formation_slot;
    u8 special_sprite_count;
    s32 base_comparison_slot;
    s32 display_squad_index;
    s32 status_flags;
    s32 leader_marker_column;
    s32 member_left;
    const u8 *unit_selected_palette;
    s32 display_pool_flag;
    s32 ordered_member_count;
    s32 member_top;
    s32 member_bottom;
    s32 member_right;
    s32 leading_marker_y;
    s32 base_marker_y;
    s32 formation_marker_y;
    s32 value_column_quotient;
    s32 slot_index;
    s32 vertical_offset_index;
    s32 sprite_y;
    s32 draw_member_value;
    s32 marker_palette_address;
    const u8 *occupancy_entry;
    const u8 *unit_atlas_address;
    s32 sprite_class;
    u8 special_sprite_index;
    s32 alternate_texture_flag;
    s32 icon_palette_address;
    s32 has_display_value;
    s32 squad_flags;
    s32 base_palette_state;
    s32 formation_palette_state;
    u8 *ordered_member_output;
    u16 current_hp;
    u16 display_value;
    u16 display_limit;
    const u16 *small_pool_values;
    u8 *leading_offset;

    u8 *base_offset;
    s32 member_position;
    u8 value_member_id;
    u8 member_id;
    s32 position;
    u8 ordered_member;
    u8 value_member_slot;
    s32 sorted_member_slot;
    s32 primary_class_argument;
    s32 use_variant_class;
    u8 secondary_class_id;
    u8 primary_class_id;

    CombatDrawCommand *unit_palette_commands;
    union {
        CombatDrawCommand *commands;
        s32 origin_y;
    } marker_work;
    u32 selection_alpha;
    u32 background_rgba_command;
    CombatDrawCommand *special_sprite_texture;
    CombatDrawCommand *unit_texture_commands;
    SquadScreenState *initial_screen;
    u32 special_sprite_texture_address;
    SquadScreenState *value_screen;
    volatile CombatDrawCommand *unit_icon_commands;
    volatile CombatDrawCommand *value_overlay_commands;
    CombatDrawCommand *position_marker_commands;
    CombatDrawCommand *formation_background;
    CombatDrawCommand *special_sprite_state;
    CombatDrawCommand *unit_sprite_pipe_sync;
    volatile CombatDrawCommand *position_marker_restore;
    volatile CombatDrawCommand *leading_marker_palette;
    volatile CombatDrawCommand *second_marker_color;
    volatile CombatDrawCommand *final_color;
    volatile CombatDrawCommand *base_marker_palette;
    volatile CombatDrawCommand *side_setup;
    CombatDrawCommand *formation_marker_palette;
    volatile CombatDrawCommand *texture_disable;

    (void)first_squad_index;
    (void)second_squad_index;
    initial_screen = D_801ED5C0;
    if (initial_screen == 0) {
        D_801ED5C8 = -1;
        D_801ED5C4 = -1;
        return;
    }
    if (D_801ED5C4 != -1) {
        screen = initial_screen;
        squad = initial_screen->first_squad;
        side_selection_slot = &D_801ED5B0;
        formation_origin = (const FormationOrigin *)&D_801F0B94;
        formation_flags = initial_screen->first_formation_flags;
        vertical_offsets = initial_screen->first_vertical_offsets;
        comparison_slot = &D_801F0B9C;
        squad_index = &D_801ED5C4;
        offset_direction = &initial_screen->first_offset_direction;
        side_alpha = &D_801F3678;
draw_side:
        side_setup = gTitleCardDisplayListCursor;
        side_setup->first = 0xDE000000;
        side_setup->second = (u32)D_801ED650;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(side_setup + 1);
        formation_pool_offset = squad == screen->second_squad ? 9 : 0;
        if (squad != 0) {
            squad_variant = squad->flags >> 7;
        } else {
            squad_variant = 0;
        }
        /* GCC 2.7.2 local-alloc keeps formation_background in v0 when its live span
         * does not compete with short 2-ref temps; reusing dead caller-saved locals
         * (v1/a0/a1/a2/a3/t0) preserves the exact retail register assignment and schedule.
         */
        {
        u32 background_rgba_scales;
        u32 background_cursor_temp;
        /* KMC barrier: preserves background command register allocation. */
        do {
            background_rgba_command = 0xD7000002;
            background_rgba_scales = 0x80008000;
            leader_marker_x = 0x073FF400;
            leader_marker_y = 0xF5400400;
        } while (0);
        formation_background = gTitleCardDisplayListCursor;
        raw_formation_slot = 0x7C1FC;
        formation_background->first = background_rgba_command;
        formation_background->second = background_rgba_scales;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(background_cursor_temp = (u32)(formation_background + 1));
        grid_origin_x = ((volatile FormationOrigin *) formation_origin)->x;
        marker_work.origin_y = ((volatile FormationOrigin *) formation_origin)->y;
        background_rgba_scales = (u32)D_801ED5C0;
        background_cursor_temp = squad_variant << 4;
        leading_palette_width = (s32)background_cursor_temp + 0x10;
        leading_offset = vertical_offsets;
        formation_background[1].first = (background_rgba_command = 0xE7000000);
        formation_background[1].second = 0;
        formation_background[2].first = (background_cursor_temp = 0xFD500000);
        formation_background[2].second = (background_rgba_scales = (u32)((SquadScreenState *)background_rgba_scales)->texture_address);
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(background_cursor_temp = (u32)(formation_background + 2));
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(background_cursor_temp = (u32)(formation_background + 3));
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(background_cursor_temp = (u32)(formation_background + 4));
        formation_background[3].first = (background_cursor_temp = 0xF5500000);
        formation_background[3].second = (background_cursor_temp = 0x07000000);
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(background_cursor_temp = (u32)(formation_background + 5));
        formation_background[4].first = (background_cursor_temp = 0xE6000000);
        formation_background[4].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(background_cursor_temp = (u32)(formation_background + 6));
        formation_background[5].first = (background_cursor_temp = 0xF3000000);
        formation_background[5].second = (u32)leader_marker_x;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(background_cursor_temp = (u32)(formation_background + 7));
        formation_background[6].first = background_rgba_command;
        formation_background[6].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(background_cursor_temp = (u32)(formation_background + 8));
        formation_background[7].first = (u32)leader_marker_y;
        formation_background[7].second = 0;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(background_cursor_temp = (u32)(formation_background + 9));
        formation_background[8].first = (background_cursor_temp = 0xF2000000);
        formation_background[8].second = (u32)raw_formation_slot;
        grid_origin_x += 0x24;
        marker_work.origin_y += 0xA;
        }
        for (slot_index = 0; slot_index < 3; ++slot_index, ++leading_offset) {
            s32 column_y;
            s32 column_group;
            leading_layer_offset = (slot_index / 9) * 0xA;
            column_group = slot_index / 3;
            leading_column = 3 * column_group;
            leading_column = slot_index - leading_column;
            leading_row = (slot_index % 9) / 3;
            column_y = leading_column * 6;
            column_y -= 0xC;
            leading_marker_y = (marker_work.origin_y + column_y) + (leading_row * 0xF) + leading_layer_offset;
            leading_marker_x = (grid_origin_x - (leading_column * 0x13)) + (leading_row * 0xA) + leading_layer_offset;
            leading_marker_y += 0xA;
            if (*offset_direction == 0) {
                leading_marker_y -= *leading_offset;
            } else {
                leading_marker_y += *leading_offset;
            }
            leading_marker_palette = gTitleCardDisplayListCursor;
            gTitleCardDisplayListCursor = (CombatDrawCommand *)(leading_marker_palette + 1);
            leading_marker_palette->first = 0xFD100000;
            gTitleCardDisplayListCursor = (CombatDrawCommand *)(leading_marker_palette + 2);
            leading_marker_palette[1].first = 0xE8000000;
            gTitleCardDisplayListCursor = (CombatDrawCommand *)(leading_marker_palette + 3);
            leading_marker_palette[2].second = 0x07000000;
            gTitleCardDisplayListCursor = (CombatDrawCommand *)(leading_marker_palette + 4);
            leading_marker_palette[3].first = 0xE6000000;
            gTitleCardDisplayListCursor = (CombatDrawCommand *)(leading_marker_palette + 5);
            leading_marker_palette[4].first = 0xF0000000;
            gTitleCardDisplayListCursor = (CombatDrawCommand *)(leading_marker_palette + 6);
            leading_marker_palette[5].first = 0xE7000000;
            leading_marker_palette[1].second = 0;
            leading_marker_palette[2].first = 0xF5000100;
            leading_marker_palette[3].second = 0;
            leading_marker_palette[4].second = 0x0703C000;
            leading_marker_palette[5].second = 0;
            leading_marker_palette->second = (s32) (((slot_index & 1) * leading_palette_width * 2) + (u32)D_801F39B0);
            func_001356A0(leading_marker_x + 1, leading_marker_y + 1, leading_marker_x + 0x20, leading_marker_y + 0x16, 0, 0);
        }
        vertical_offset_index = 3;
        slot_index = 0;
        do {
            s32 column_group;
            s32 layer_group;
            s32 column_y;
            layer_group = slot_index / 9;
            column_group = slot_index / 3;
            formation_x = (squad_variant * 0x10) + 0x10;
            base_offset = vertical_offsets + vertical_offset_index;
            base_layer_index = 9 * layer_group;
            base_layer_index = slot_index - base_layer_index;
            base_layer_offset = layer_group * 0xA;
            base_column = 3 * column_group;
            base_column = slot_index - base_column;
            base_row = base_layer_index / 3;
            column_y = (base_column * 6) - 0xC;
            base_marker_y = (marker_work.origin_y + column_y) + (base_row * 0xF) + base_layer_offset;
            base_marker_x = (grid_origin_x - (base_column * 0x13)) + (base_row * 0xA) + base_layer_offset;
            base_marker_y += 5;
            if (*offset_direction == 0) {
                base_marker_y -= *base_offset;
            } else {
                base_marker_y += *base_offset;
            }
            base_selector_mode = D_801F0DE0;
            base_palette_state = 1;
            if (base_selector_mode == 0x28) {
                if (D_801ED5B0 != -1 || D_801ED5B4 != -1) {
                    if (D_8021B508 != -1) {
                        s32 base_comparison_slot = *comparison_slot;
                        if (base_comparison_slot != -1) {
                            if (slot_index == base_comparison_slot) {
                                base_palette_state = 2;
                                goto select_base_palette;
                            }
                            occupancy_entry = &D_8021B4F0[formation_pool_offset + slot_index];
                            base_palette_state = 2;
                            if (*occupancy_entry != 0) {
                                goto select_base_palette;
                            }
                            base_palette_state = slot_index == *side_selection_slot;
                        } else {
                            occupancy_entry = &D_8021B4F0[formation_pool_offset + slot_index];
                            base_palette_state = 2;
                            if (*occupancy_entry != 0) {
                                goto select_base_palette;
                            }
                            base_palette_state = slot_index == *side_selection_slot;
                        }
                    } else {
                        base_palette_state = slot_index == *side_selection_slot;
                    }
                }
            } else {
                base_selected_slot = *side_selection_slot;
                base_palette_state = 1;
                if (base_selected_slot != -1) {
                    base_palette_state = *comparison_slot;
                    if (base_palette_state == -1) {
                        base_palette_state = slot_index == base_selected_slot;
                    } else if (base_selector_mode == 0x18) {
                        if (slot_index == base_palette_state) {
                            base_palette_state = 2;
                        } else {
                            base_palette_state = 2;
                            if (D_8021B330[slot_index] != 0) {
                                goto select_base_palette;
                            }
                            base_palette_state = slot_index == base_selected_slot;
                        }
                    } else if (slot_index == base_palette_state) {
                        base_palette_state = 2;
                    } else {
                        base_palette_state = slot_index == base_selected_slot;
                    }
                }
            }
select_base_palette:
            switch (base_palette_state) {
            case 0:
                palette_bank = slot_index & 1;
                marker_palette_address = (palette_bank * formation_x * 2) + (u32)D_801F39B0;
                break;
            case 1:
                palette_bank = slot_index & 1;
                marker_palette_address = (palette_bank * formation_x * 2) + (u32)D_801ED5D0;
                break;
            case 2:
                marker_palette_address = (u32)D_801F3A10;
                break;
            default:
                marker_palette_address = 0;
                break;
            }
            base_marker_palette = gTitleCardDisplayListCursor;
            gTitleCardDisplayListCursor = (CombatDrawCommand *)(base_marker_palette + 1);
            base_marker_palette->first = 0xFD100000;
            gTitleCardDisplayListCursor = (CombatDrawCommand *)(base_marker_palette + 2);
            base_marker_palette[1].first = 0xE8000000;
            gTitleCardDisplayListCursor = (CombatDrawCommand *)(base_marker_palette + 3);
            base_marker_palette[2].second = 0x07000000;
            gTitleCardDisplayListCursor = (CombatDrawCommand *)(base_marker_palette + 4);
            base_marker_palette[3].first = 0xE6000000;
            gTitleCardDisplayListCursor = (CombatDrawCommand *)(base_marker_palette + 5);
            base_marker_palette[4].first = 0xF0000000;
            gTitleCardDisplayListCursor = (CombatDrawCommand *)(base_marker_palette + 6);
            base_marker_palette->second = marker_palette_address;
            base_marker_palette[1].second = 0;
            base_marker_palette[2].first = 0xF5000100;
            base_marker_palette[3].second = 0;
            base_marker_palette[4].second = 0x0703C000;
            base_marker_palette[5].first = 0xE7000000;
            base_marker_palette[5].second = 0;
            func_001356A0(base_marker_x + 1, base_marker_y + 1, base_marker_x + 0x20, base_marker_y + 0x16, 0, 0);
            ++slot_index;
            ++vertical_offset_index;
            if (slot_index > 5) {
                break;
            }
        } while (1);
        slot_index = 0;
        leading_palette_width = (squad_variant * 0x10) + 0x10;
        for (; slot_index < 15; ++slot_index, ++vertical_offset_index) {
            s32 column_group;
            s32 layer_group;
            s32 position_within_grid;
            s32 column_y;
            layer_group = slot_index / 9;
            column_group = slot_index / 3;
            position_within_grid = 9 * layer_group;
            position_within_grid = slot_index - position_within_grid;
            formation_layer_offset = layer_group * 0xA;
            formation_column = 3 * column_group;
            formation_column = slot_index - formation_column;
            formation_row = position_within_grid / 3;
            column_y = (formation_column * 6) - 0xC;
            formation_marker_y = (marker_work.origin_y + column_y) + (formation_row * 0xF) + formation_layer_offset;
            formation_marker_x = (grid_origin_x - (formation_column * 0x13)) + (formation_row * 0xA) + formation_layer_offset;
            if (*offset_direction == 0) {
                formation_marker_y -= vertical_offsets[vertical_offset_index];
            } else {
                formation_marker_y += vertical_offsets[vertical_offset_index];
            }
            raw_formation_slot = slot_index;
            if (slot_index >= 9) {
                slot_index -= 6;
            }
            formation_selector_mode = D_801F0DE0;
            if (formation_selector_mode == 0x28) {
                if (D_801ED5B0 != -1 || D_801ED5B4 != -1) {
                    if (D_8021B508 != -1) {
                        s32 formation_comparison_slot = *comparison_slot;
                        if (formation_comparison_slot != -1) {
                            formation_palette_state = 2;
                            if (slot_index != formation_comparison_slot) {
                                if (D_8021B4F0[slot_index + formation_pool_offset] != 0) {
                                    goto select_formation_palette;
                                }
                                formation_palette_state = slot_index == *side_selection_slot;
                            }
                        } else {
                            formation_palette_state = D_8021B4F0[slot_index + formation_pool_offset] != 0 ? 2 : (slot_index == *side_selection_slot);
                        }
                    } else {
                        formation_palette_state = slot_index == *side_selection_slot;
                    }
                } else {
                    formation_palette_state = 1;
                }
            } else {
                formation_selected_slot = *side_selection_slot;
                formation_palette_state = 1;
                if (formation_selected_slot != -1) {
                    formation_palette_state = *comparison_slot;
                    if (formation_palette_state == -1) {
                        formation_palette_state = slot_index == formation_selected_slot;
                    } else if (formation_selector_mode == 0x18) {
                        if (slot_index == formation_palette_state) {
                            formation_palette_state = 2;
                        } else {
                            formation_palette_state = 2;
                            if (D_8021B330[slot_index] != 0) {
                                goto select_formation_palette;
                            }
                            formation_palette_state = slot_index == formation_selected_slot;
                        }
                    } else if (slot_index == formation_palette_state) {
                        formation_palette_state = 2;
                    } else {
                        formation_palette_state = slot_index == formation_selected_slot;
                    }
                }
            }
select_formation_palette:
            switch (formation_palette_state) {
            case 0:
                palette_bank = slot_index & 1;
                marker_palette_address = (palette_bank * leading_palette_width * 2) + (u32)D_801F39B0;
                break;
            case 1:
                palette_bank = slot_index & 1;
                marker_palette_address = (palette_bank * leading_palette_width * 2) + (u32)D_801ED5D0;
                break;
            case 2:
                marker_palette_address = (u32)D_801F3A10;
                break;
            default:
                marker_palette_address = 0;
                break;
            }
            slot_index = raw_formation_slot;
            formation_marker_palette = gTitleCardDisplayListCursor;
            gTitleCardDisplayListCursor = (CombatDrawCommand *)(formation_marker_palette + 1);
            formation_marker_palette->first = 0xFD100000;
            gTitleCardDisplayListCursor = (CombatDrawCommand *)(formation_marker_palette + 2);
            formation_marker_palette[1].first = 0xE8000000;
            gTitleCardDisplayListCursor = (CombatDrawCommand *)(formation_marker_palette + 3);
            formation_marker_palette[2].second = 0x07000000;
            gTitleCardDisplayListCursor = (CombatDrawCommand *)(formation_marker_palette + 4);
            formation_marker_palette[3].first = 0xE6000000;
            gTitleCardDisplayListCursor = (CombatDrawCommand *)(formation_marker_palette + 5);
            formation_marker_palette[4].first = 0xF0000000;
            gTitleCardDisplayListCursor = (CombatDrawCommand *)(formation_marker_palette + 6);
            formation_marker_palette->second = marker_palette_address;
            formation_marker_palette[1].second = 0;
            formation_marker_palette[2].first = 0xF5000100;
            formation_marker_palette[5].first = 0xE7000000;
            ((volatile CombatDrawCommand *)formation_marker_palette)[3].second = 0;
            formation_marker_palette[4].second = (background_rgba_command = 0x0703C000);
            formation_marker_palette[5].second = 0;
            if ((u32)(slot_index - 6) >= 3U) {
                switch (formation_flags[slot_index]) {
                case 11:
                    func_001356A0(formation_marker_x + 1, formation_marker_y + 1,
                                  formation_marker_x + 0x1A, formation_marker_y + 0x17, 0, 0x69);
                    break;
                case 10:
                    func_001356A0(formation_marker_x + 1, formation_marker_y + 4,
                                  formation_marker_x + 0x16, formation_marker_y + 0x16, 0, 0x3E);
                    break;
                case 7:
                    func_001356A0(formation_marker_x + 1, formation_marker_y + 1,
                                  formation_marker_x + 0x20, formation_marker_y + 0x13, 0, 0x51);
                    break;
                case 5:
                    func_001356A0(formation_marker_x + 0xA, formation_marker_y + 4,
                                  formation_marker_x + 0x1F, formation_marker_y + 0x17, 0, 0x3E);
                    break;
                case 3:
                    func_001356A0(formation_marker_x + 1, formation_marker_y + 1,
                                  formation_marker_x + 0x20, formation_marker_y + 0x12, 0, 0x19);
                    break;
                case 2:
                    func_001356A0(formation_marker_x + 1, formation_marker_y + 4,
                                  formation_marker_x + 0x11, formation_marker_y + 0x12, 0, 0x2C);
                    break;
                case 1:
                    func_001356A0(formation_marker_x + 0xA, formation_marker_y + 1,
                                  formation_marker_x + 0x1A, formation_marker_y + 0xE, 0, 0x2C);
                    break;
                case 15:
                    goto draw_full_cell;
                }
            } else {
draw_full_cell:
                func_001356A0(formation_marker_x + 1, formation_marker_y + 1, formation_marker_x + 0x20, formation_marker_y + 0x16, 0, 0);
            }
        }
        texture_disable = gTitleCardDisplayListCursor;
        gTitleCardDisplayListCursor = (CombatDrawCommand *)(texture_disable + 1);
        texture_disable->first = 0xD7000000;
        texture_disable->second = 0x80008000;
        if (squad != 0) {
            position_order = D_801F02B8;
            func_00023780(D_801F0B84, 9);
            func_00023780(D_801F3998, 5);
            for (slot_index = 0; slot_index < 5; ++slot_index) {
                u8 *member_slot_address = (u8 *)squad + slot_index;
                member_position = member_slot_address[2];
                if (member_position != 0) {
                    member_position = member_slot_address[7];
                    position = 0;
                    do {
                        if (position_order.positions[position] == member_position) {
                            goto record_position_order;
                        }
                        ++position;
                    } while (position < 9);
record_position_order:
                    D_801F0B84[position] = slot_index + 1;
                }
            }
            ordered_member_count = 0;
            slot_index = 0;
            ordered_member_output = D_801F3998;
            do {
                ordered_member = D_801F0B84[slot_index];
                slot_index += 1;
                if (ordered_member != 0) {
                    *ordered_member_output = ordered_member - 1;
                    ordered_member_output += 1;
                    ordered_member_count += 1;
                }
            } while (slot_index < 9);
            slot_index = ordered_member_count;
            if (ordered_member_count < 5) {
                do {
                    D_801F3998[slot_index] = 0xFF;
                    slot_index += 1;
                } while (slot_index < 5);
            }
            {
            u32 palette_tile_opcode;
            u32 palette_load_opcode;
            u32 regular_palette_image_command = 0xFD100000U;
            u32 icon_palette_image_command = 0xFD100000;
            u32 sprite_pipe_sync = 0xE7000000;
            slot_index = 0;
            palette_tile_opcode = 0xF5;
            palette_load_opcode = 0xF0000000;
            for (; slot_index < 5 &&
                 (sorted_member_slot = D_801F3998[slot_index]) != 0xFF; ++slot_index) {
                member_id = squad->members[sorted_member_slot];
                if (member_id == 0) {
                    continue;
                }
                position = squad->positions[sorted_member_slot];
                position_column_group = position / 3;
                {
                    formation_x = formation_origin->x + 0x2C;
                    sprite_y = formation_origin->y + 0xC;
                    position_layer = position / 9;
                    position_column = position - (position_column_group * 3);
                    {
                        s32 x_after_column;
                        position_within_layer = position - position_layer * 9;
                        x_after_column = formation_x - position_column * 0x13;
                        position_row = position_within_layer / 3;
                        layer_offset = position_layer * 0xA;
                        formation_x = (x_after_column + position_row * 0xA) + layer_offset;
                    }
                    sprite_y = (sprite_y + position_column * 6) + position_row * 0xF + layer_offset;
                    if (member_id >= 0x64U) {
                        special_sprite_count = func_00040FF4(*squad_index >= 30, member_id);
                        if (special_sprite_count != 0) {
                            u32 special_tile_size;
                            u32 special_sprite_texture_offset;
                            u32 special_sprite_color;
                            special_sprite_state = gTitleCardDisplayListCursor;
                            gTitleCardDisplayListCursor = (CombatDrawCommand *)(special_sprite_state + 1);
                            special_sprite_state[0].first = 0xE7000000;
                            special_sprite_state[0].second = 0;
                            gTitleCardDisplayListCursor = (CombatDrawCommand *)(special_sprite_state + 2);
                            special_sprite_state[1].first = 0xE200001C;
                            special_sprite_state[1].second = 0x504240;
                            gTitleCardDisplayListCursor = (CombatDrawCommand *)(special_sprite_state + 3);
                            special_sprite_state[2].first = 0xFCFF9BFF;
                            special_sprite_state[2].second = 0xFF34FE7F;
                            gTitleCardDisplayListCursor = (CombatDrawCommand *)(special_sprite_state + 4);
                            special_sprite_state[3].first = 0xFB000000;
                            /* KMC barrier: preserves special sprite alpha load scheduling. */
                            do {
                                special_sprite_color = (u8) *side_alpha;
                            } while (0);
                            special_sprite_state[3].second = special_sprite_color;
                            special_sprite_index = special_sprite_count - 1;
                            emit_special_member_palette(screen, member_id,
                                    squad_variant, palette_tile_opcode, palette_load_opcode,
                                    regular_palette_image_command);
                            {
                                u32 special_enable = 0xD7000002;
                                volatile CombatDrawCommand *texture_packet_words;
                                u32 *texture_word;

                                special_sprite_texture = gTitleCardDisplayListCursor;
                                texture_packet_words = special_sprite_texture;
                                member_top = sprite_y - 0x18;
                                member_bottom = sprite_y;
                                texture_word = (u32 *)((u8 *)special_sprite_texture + 4);
                                *texture_word = 0x80008000;
                                texture_word = (u32 *)((u8 *)special_sprite_texture + 0);
                                *texture_word = special_enable;
                                texture_word = (u32 *)((u8 *)special_sprite_texture + 8);
                                *texture_word = 0xFD500000;
                                gTitleCardDisplayListCursor = special_sprite_texture + 1;
                                special_texture_base_field = &screen->texture_base;
                                gTitleCardDisplayListCursor = special_sprite_texture + 2;
                                gTitleCardDisplayListCursor = special_sprite_texture + 3;
                                special_sprite_texture_address = (u32)*special_texture_base_field;
                                special_sprite_texture[2].first = 0xF5500000;
                                special_sprite_texture[2].second = 0x07080200;
                                EMIT_TEXTURE_COMMAND(special_sprite_texture, 3, 0xE6000000, 0);
                                EMIT_TEXTURE_COMMAND(special_sprite_texture, 4, 0xF3000000, 0x070BF400);
                                EMIT_TEXTURE_COMMAND(special_sprite_texture, 5, 0xE7000000, 0);
                                EMIT_TEXTURE_COMMAND(special_sprite_texture, 6, 0xF5480400, 0x80200);
                                EMIT_TEXTURE_COMMAND(special_sprite_texture, 7, 0xF2000000, 0x3C05C);
                            }
                            special_sprite_texture_offset = (special_sprite_index & 0xFF) * 0x180;
                            special_sprite_texture_offset += 0x400;
                            special_sprite_texture[1].second = (s32)(special_sprite_texture_address + special_sprite_texture_offset);
                            func_001356A0(formation_x, member_top, formation_x + 0x10, member_bottom, 0, 0);
                            continue;
                        }
                        continue;
                    }
                    {
                        s32 member_palette_bit;
                        if (*squad_index >= 0x1E) {
                            primary_class_id = g_scenario_character_records[member_id].primary_class_id;
                            secondary_class_id = g_scenario_character_records[member_id].secondary_class_id;
                            current_hp = g_scenario_character_records[member_id].hp;
                            member_palette_bit = g_scenario_character_records[member_id].status_flags & 4;
                        } else {
                            primary_class_id = g_player_character_records[member_id].record.primary_class_id;
                            secondary_class_id = g_player_character_records[member_id].record.secondary_class_id;
                            current_hp = g_player_character_records[member_id].record.hp;
                            member_palette_bit = g_player_character_records[member_id].record.status_flags & 4;
                        }
                        /* KMC barrier: preserves status_flags register allocation. */
                        do {
                            status_flags = member_palette_bit & 0xFF;
                        } while (0);
                    }
                    primary_class_argument = primary_class_id & 0xFF;
                    secondary_class_argument = secondary_class_id & 0xFF;
                    unit_size = D_8016DE1C(primary_class_argument, secondary_class_argument);
                    sprite_class = func_00043e18(primary_class_argument, secondary_class_argument);
                    unit_sprite_pipe_sync = gTitleCardDisplayListCursor++;
                    unit_sprite_pipe_sync->first = 0xE7000000;
                    unit_sprite_pipe_sync->second = 0;
                    switch (unit_size) {
                    case 1: {
                        u32 unit_texture_offset;
                        u32 texture_load_sync;
                        u32 unit_color;
                        u32 palette_image_sync;
                        if (primary_class_argument == 0x5D) {
                            use_variant_class = 1;
                        } else {
                            use_variant_class = 0;
                        }
                        if (squad_variant & use_variant_class) {
                            secondary_class_id = 0x72;
                            primary_class_id = 0x72;
                            sprite_class = func_00043e18(0x72, 0x72);
                        }
                        primary_class_id = g_class_records[primary_class_id & 0xFF].related_class_id
                            == secondary_class_id ? primary_class_id : secondary_class_id;
                        if (current_hp == 0) {
                            unit_atlas_address = (const u8 *)D_801ED5B8;
                            alternate_texture_flag = D_8018ECE4[primary_class_id][0] & 0x80;
                            goto block_152;
                        }
                        if (status_flags != 0) {
                            unit_atlas_address = (const u8 *)D_801ED5BC;
                            alternate_texture_flag = D_8018ECE4[primary_class_id][0] & 0x80;
block_152:
                            if (alternate_texture_flag != 0) {
                                unit_atlas_address += 0x400;
                            }
                        } else if (D_8018ECE4[primary_class_id][0] & 0x80) {
                            unit_atlas_address = (const u8 *)screen->alternate_texture_base;
                        } else {
                            unit_atlas_address = (const u8 *)screen->texture_base;
                        }
                        unit_palette_commands = gTitleCardDisplayListCursor;
                        gTitleCardDisplayListCursor = (CombatDrawCommand *)(unit_palette_commands + 1);
                        unit_palette_commands[0].first = 0xE7000000;
                        unit_palette_commands[0].second = 0;
                        gTitleCardDisplayListCursor = (CombatDrawCommand *)(unit_palette_commands + 2);
                        unit_palette_commands[1].first = 0xE200001C;
                        unit_palette_commands[1].second = 0x504240;
                        gTitleCardDisplayListCursor = (CombatDrawCommand *)(unit_palette_commands + 3);
                        unit_palette_commands[2].first = 0xFCFF9BFF;
                        unit_palette_commands[2].second = 0xFF34FE7F;
                        gTitleCardDisplayListCursor = (CombatDrawCommand *)(unit_palette_commands + 4);
                        unit_palette_commands[3].first = 0xFB000000;
                        /* KMC barrier: preserves selection_alpha load scheduling. */
                        do {
                            selection_alpha = (u8) *side_alpha;
                        } while (0);
                        unit_palette_commands[4].first = regular_palette_image_command;
                        unit_palette_commands[3].second = selection_alpha;
                        gTitleCardDisplayListCursor = (CombatDrawCommand *)(unit_palette_commands + 5);
                        if (squad_variant != 0) {
                            unit_selected_palette = unit_atlas_address;
                        } else {
                            unit_selected_palette = unit_atlas_address + 0x200;
                        }
                        palette_image_sync = 0xE8000000;
                        gTitleCardDisplayListCursor = (CombatDrawCommand *)(unit_palette_commands + 6);
                        unit_palette_commands[4].second = (u32)unit_selected_palette;
                        unit_palette_commands[5].first = palette_image_sync;
                        unit_palette_commands[5].second = 0;
                        gTitleCardDisplayListCursor = (CombatDrawCommand *)(unit_palette_commands + 7);
                        unit_palette_commands[6].first = (palette_tile_opcode << 24) | 0x100U;
                        gTitleCardDisplayListCursor = (CombatDrawCommand *)(unit_palette_commands + 8);
                        unit_palette_commands[6].second = 0x07000000;
                        unit_palette_commands[7].first = 0xE6000000;
                        unit_palette_commands[7].second = 0;
                        gTitleCardDisplayListCursor = (CombatDrawCommand *)(unit_palette_commands + 9);
                        ((volatile CombatDrawCommand *)unit_palette_commands)[8].second = 0x073FC000;
                        gTitleCardDisplayListCursor = (CombatDrawCommand *)(unit_palette_commands + 10);
                        unit_palette_commands[8].first = palette_load_opcode;
                        unit_palette_commands[9].first = 0xE7000000;
                        unit_palette_commands[9].second = 0;
                        if (D_8018ECE4[primary_class_id][0] & 0x80) {
                            unit_atlas_address = (const u8 *)screen->alternate_texture_base;
                        } else {
                            unit_atlas_address = (const u8 *)screen->texture_base;
                        }
                        member_top = sprite_y - 0x18;
                        member_bottom = sprite_y;
                        unit_texture_commands = gTitleCardDisplayListCursor;
                        gTitleCardDisplayListCursor = (CombatDrawCommand *)(unit_texture_commands + 1);
                        unit_texture_commands->first = 0xFD500000;
                        unit_texture_offset = (sprite_class & 0xFF) * 0x180;
                        unit_texture_offset += 0x400;
                        unit_texture_commands->second = (u32)(unit_atlas_address + unit_texture_offset);
                        gTitleCardDisplayListCursor = (CombatDrawCommand *)(unit_texture_commands + 2);
                        unit_texture_commands[1].first = 0xF5500000;
                        unit_texture_commands[1].second = 0x07080200;
                        texture_load_sync = 0xE6000000;
                        gTitleCardDisplayListCursor = unit_texture_commands + 3;
                        unit_texture_commands[2].second = 0;
                        unit_texture_commands[2].first = texture_load_sync;
                        EMIT_TEXTURE_COMMAND(unit_texture_commands, 3, 0xF3000000, 0x070BF400);
                        EMIT_TEXTURE_COMMAND(unit_texture_commands, 4, 0xE7000000, 0);
                        EMIT_TEXTURE_COMMAND(unit_texture_commands, 5, 0xF5480400, 0x80200);
                        EMIT_TEXTURE_COMMAND(unit_texture_commands, 6, 0xF2000000, 0x3C05C);
                        func_001356A0(formation_x, member_top, formation_x + 0x10, member_bottom, 0, 0);
                        continue;
                    }
                    case 2: {
                        union {
                            SquadScreenState *screen;
                            u32 word;
                        } icon_texture_setup;
                        const u8 *icon_texture_base;
                        u32 texture_offset;
                        u32 icon_color_payload;
                        u32 icon_alpha;
                        u32 icon_bank_or_size;
                        u32 palette_input_or_render_header;
                        u32 palette_condition_or_extent;
                        palette_condition_or_extent = (u32)status_flags;
                        if (current_hp == 0) {
                            icon_palette_address = (s32)(u32)((u8 *)D_801ED5B8 + 0x800);
                        } else if (palette_condition_or_extent != 0) {
                            icon_palette_address = (s32)(u32)((u8 *)D_801ED5BC + 0x800);
                        } else {
                            palette_input_or_render_header = (u32)screen;
                            icon_palette_address = (s32)(u32)((SquadScreenState *)palette_input_or_render_header)->icon_texture_base;
                        }
                        unit_icon_commands = gTitleCardDisplayListCursor;
                        unit_icon_commands->first = sprite_pipe_sync;
                        ((CombatDrawCommand *)unit_icon_commands)->second = 0;
                        unit_icon_commands[1].first = icon_palette_image_command;
                        unit_atlas_address = (const u8 *)icon_palette_address;
                        gTitleCardDisplayListCursor = (CombatDrawCommand *)(unit_icon_commands + 1);
                        gTitleCardDisplayListCursor = (CombatDrawCommand *)(unit_icon_commands + 2);
                        icon_bank_or_size = squad_variant;
                        if (icon_bank_or_size == 0) {
                            unit_atlas_address += 0x200;
                        }
                        unit_icon_commands[1].second = (u32)unit_atlas_address;
                        ((u32 *)unit_icon_commands)[4] = 0xE8000000;
                        ((u32 *)unit_icon_commands)[5] = 0;
                        gTitleCardDisplayListCursor = (CombatDrawCommand *)(unit_icon_commands + 3);
                        gTitleCardDisplayListCursor = (CombatDrawCommand *)(unit_icon_commands + 4);
                        ((CombatDrawCommand *)unit_icon_commands)[3].first = (palette_tile_opcode << 24) | 0x100U;
                        gTitleCardDisplayListCursor = (CombatDrawCommand *)(unit_icon_commands + 5);
                        gTitleCardDisplayListCursor = (CombatDrawCommand *)(unit_icon_commands + 6);
                        gTitleCardDisplayListCursor = (CombatDrawCommand *)(unit_icon_commands + 7);
                        gTitleCardDisplayListCursor = (CombatDrawCommand *)(unit_icon_commands + 8);
                        ((u32 *)unit_icon_commands)[9] = 0;
                        icon_color_payload = 0x073FC000;
                        ((CombatDrawCommand *)unit_icon_commands)[5].second = icon_color_payload;
                        gTitleCardDisplayListCursor = (CombatDrawCommand *)(unit_icon_commands + 9);
                        ((u32 *)unit_icon_commands)[13] = 0;
                        ((u32 *)unit_icon_commands)[14] = 0xE200001C;
                        ((u32 *)unit_icon_commands)[15] = 0x504240;
                        gTitleCardDisplayListCursor = (CombatDrawCommand *)(unit_icon_commands + 10);
                        unit_icon_commands[8].first = 0xFCFF9BFF;
                        unit_icon_commands[8].second = 0xFF34FE7F;
                        unit_icon_commands[9].first = 0xFB000000;
                        palette_condition_or_extent = 0x071BF200;
                        palette_input_or_render_header = 0xF5480800;
                        icon_bank_or_size = 0x7C06C;
                        unit_icon_commands[3].second = 0x07000000;
                        unit_icon_commands[4].first = 0xE6000000;
                        unit_icon_commands[5].first = palette_load_opcode;
                        unit_icon_commands[6].first = sprite_pipe_sync;
                        member_left = formation_x - 8;
                        member_top = sprite_y - 0x1C;
                        member_bottom = sprite_y;
                        member_right = formation_x + 0x18;
                        icon_alpha = ((u8 *)side_alpha)[3];
                        unit_icon_commands[10].first = 0xFD500000;
                        unit_icon_commands[9].second = icon_alpha;
                        gTitleCardDisplayListCursor = (CombatDrawCommand *)(unit_icon_commands + 11);
                        gTitleCardDisplayListCursor = (CombatDrawCommand *)(unit_icon_commands + 12);
                        icon_texture_setup.screen = screen;
                        icon_texture_base = (const u8 *)*(void *volatile *)&icon_texture_setup.screen->icon_texture_base;
                        ((CombatDrawCommand *)unit_icon_commands)[11].first = 0xF5500000;
                        texture_offset = (sprite_class & 0xFF) * 0x380 + 0x400;
                        icon_texture_setup.word = 0x07000000;
                        unit_icon_commands[11].second = icon_texture_setup.word;
                        unit_icon_commands[10].second = (u32)(icon_texture_base + texture_offset);
                        EMIT_TEXTURE_COMMAND((CombatDrawCommand *)unit_icon_commands, 12, 0xE6000000, 0);
                        EMIT_TEXTURE_COMMAND((CombatDrawCommand *)unit_icon_commands, 13, 0xF3000000, palette_condition_or_extent);
                        EMIT_TEXTURE_COMMAND((CombatDrawCommand *)unit_icon_commands, 14, 0xE7000000, 0);
                        EMIT_TEXTURE_COMMAND((CombatDrawCommand *)unit_icon_commands, 15, palette_input_or_render_header, 0);
                        EMIT_TEXTURE_COMMAND((CombatDrawCommand *)unit_icon_commands, 16, 0xF2000000, icon_bank_or_size);
                        func_001356A0(member_left, member_top, member_right, member_bottom, 0, 0);
                        continue;
                    }
                    default:
                        continue;
                    }
                }
            }
            }
            if (func_0005c110(0x27) == 0) {
                display_squad_index = *squad_index;
                display_pool_flag = 0;
                if (display_squad_index >= 0x1E) {
                    squad_flags = g_map_unit_ptrs[display_squad_index]->flags;
                    if (squad_flags & 0x01000008) {
                        if (squad_flags & 8) {
                            display_pool_flag = 1;
                        }
                        goto block_181;
                    }
                } else {
block_181:
                    {
                    FormationOrigin *value_origin = (FormationOrigin *)formation_origin;
                    u32 value_palette_tile = 0xF5000100;
                    u32 value_palette_load = 0x0703C000;
                    u32 value_texture_load = 0x073FF200;
                    u32 value_render_tile = 0xF5400800;
                    u32 value_tile_size = 0xFC0FC;
                    u32 value_sync_word = 0xE7000000;
                    value_overlay_commands = gTitleCardDisplayListCursor;
                    status_flags = display_pool_flag;
                    display_pool_variant = squad_variant | status_flags;
                    value_screen = D_801ED5C0;
                    value_overlay_commands->first = value_sync_word;
                    value_overlay_commands->second = 0;
                    value_overlay_commands[1].first = 0xFD100000;
                    value_palette_address = (u32)value_screen->value_texture_address;
                    value_overlay_commands[3].first = value_palette_tile;
                    value_overlay_commands[2].first = 0xE8000000;
                    value_overlay_commands[2].second = 0;
                    value_overlay_commands[3].second = 0x07000000;
                    value_overlay_commands[4].first = 0xE6000000;
                    value_overlay_commands[4].second = 0;
                    {
                        ((CombatDrawCommand *)value_overlay_commands)[5].first = 0xF0000000;
                        value_overlay_commands[5].second = value_palette_load;
                    }
                    value_overlay_commands[6].first = value_sync_word;
                    value_overlay_commands[6].second = 0;
                    value_overlay_commands[7].first = 0xFD500000;
                    value_overlay_commands[1].second = (s32) value_palette_address;
                    value_texture_address = (u32)value_screen->value_texture_address;
                    slot_index = 0;
                    gTitleCardDisplayListCursor = (CombatDrawCommand *)(value_overlay_commands + 1);
                    gTitleCardDisplayListCursor = (CombatDrawCommand *)(value_overlay_commands + 2);
                    gTitleCardDisplayListCursor = (CombatDrawCommand *)(value_overlay_commands + 3);
                    gTitleCardDisplayListCursor = (CombatDrawCommand *)(value_overlay_commands + 4);
                    gTitleCardDisplayListCursor = (CombatDrawCommand *)(value_overlay_commands + 5);
                    gTitleCardDisplayListCursor = (CombatDrawCommand *)(value_overlay_commands + 6);
                    gTitleCardDisplayListCursor = (CombatDrawCommand *)(value_overlay_commands + 7);
                    gTitleCardDisplayListCursor = (CombatDrawCommand *)(value_overlay_commands + 8);
                    gTitleCardDisplayListCursor = (CombatDrawCommand *)(value_overlay_commands + 9);
                    gTitleCardDisplayListCursor = (CombatDrawCommand *)(value_overlay_commands + 10);
                    value_overlay_commands[8].first = 0xF5500000;
                    value_overlay_commands[8].second = 0x07000000;
                    value_overlay_commands[9].first = 0xE6000000;
                    value_overlay_commands[7].second = value_texture_address + 0x20;
                    value_overlay_commands[9].second = 0;
                    gTitleCardDisplayListCursor = (CombatDrawCommand *)(value_overlay_commands + 11);
                    value_overlay_commands[10].first = 0xF3000000;
                    gTitleCardDisplayListCursor = (CombatDrawCommand *)(value_overlay_commands + 12);
                    gTitleCardDisplayListCursor = (CombatDrawCommand *)(value_overlay_commands + 13);
                    gTitleCardDisplayListCursor = (CombatDrawCommand *)(value_overlay_commands + 14);
                    value_overlay_commands[10].second = value_texture_load;
                    value_overlay_commands[11].first = value_sync_word;
                    value_overlay_commands[11].second = 0;
                    value_overlay_commands[12].first = value_render_tile;
                    value_overlay_commands[12].second = 0;
                    value_overlay_commands[13].first = 0xF2000000;
                    value_overlay_commands[13].second = value_tile_size;
                    value_origin_x = value_origin->x + 0x2C;
                    formation_y = value_origin->y + 0xC;
                    small_pool_values = g_player_soldier_hp_table;
                    }
                    for (; slot_index < 5; ++slot_index) {
                    value_member_slot = D_801F3998[slot_index];
                    draw_member_value = 1;
                    if (value_member_slot == 0xFF) {
                        break;
                    }
                    {
                        value_member_id = squad->members[value_member_slot];
                        if (value_member_id != 0) {
                            position = squad->positions[value_member_slot];
                            if (value_member_id >= 0x64U) {
                                if (display_pool_variant != 0) {
                                    display_value = D_8019532C[value_member_id];
                                    display_limit = D_801953F2;
                                    has_display_value = display_value != 0;
                                } else {
                                    display_value = small_pool_values[value_member_id];
                                    display_limit = small_pool_values[99];
                                    has_display_value = display_value != 0;
                                }
                                draw_member_value &= -has_display_value;
                                goto block_192;
                            }
                            if (display_pool_variant != 0) {
                                display_value = g_scenario_character_records[value_member_id].hp;
                                display_limit = g_scenario_character_records[value_member_id].max_hp;
                            } else {
                                display_value = g_player_character_records[value_member_id].record.hp;
                                display_limit = g_player_character_records[value_member_id].record.max_hp;
                            }
block_192:
                            {
                                s32 layer_quotient;
                                s32 within_layer;
                                value_column_quotient = position / 3;
                                value_column = position - (value_column_quotient * 3);
                                value_column_x = value_origin_x - (value_column * 0x13);
                                layer_quotient = position / 9;
                                within_layer = position - layer_quotient * 9;
                                value_row = within_layer / 3;
                                value_layer_offset = layer_quotient * 0xA;
                            }
                            value_x = (value_column_x) + (value_row * 0xA) + value_layer_offset;
                            value_y = formation_y + (value_column * 6) + (value_row * 0xF) + value_layer_offset;
                            if (draw_member_value & 0xFFFF) {
                                member_value = display_value & 0xFFFF;
                                func_00136738(value_x, value_y - 6, member_value, display_limit);
                                if (member_value != 0) {
                                    func_00136970(value_x, value_y - 9, member_value, -3);
                                }
                            }
                        }
                    }
                    }
                }
            }
            if (squad->members[0] != 0) {
                s32 leader_layer;
                s32 leader_projection_work;
                s32 leader_column_group;
                s32 leader_origin_x;
                s32 leader_origin_y;
                s32 leader_column_y;
                s32 leader_column_x;
                s32 leader_marker_left;
                position = squad->positions[0];
                leader_column_group = position / 3;
                leader_layer = position / 9;
                leader_origin_x = ((FormationOrigin *)formation_origin)->x;
                leader_origin_y = ((FormationOrigin *)formation_origin)->y;
                position_marker_commands = gTitleCardDisplayListCursor;
                gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_marker_commands + 1);
                position_marker_commands[0].first = 0xE7000000;
                position_marker_commands[0].second = 0;
                gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_marker_commands + 2);
                position_marker_commands[1].first = 0xE3001001;
                position_marker_commands[1].second = 0;
                gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_marker_commands + 3);
                position_marker_commands[2].first = 0xFD100000;
                position_marker_commands[2].second = (u32)D_801F0BCC;
                gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_marker_commands + 4);
                position_marker_commands[3].first = 0xF5100000;
                position_marker_commands[3].second = 0x07000000;
                gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_marker_commands + 5);
                position_marker_commands[4].first = 0xE6000000;
                position_marker_commands[4].second = 0;
                gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_marker_commands + 6);
                position_marker_commands[5].first = 0xF3000000;
                position_marker_commands[5].second = 0x070D7156;
                gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_marker_commands + 7);
                position_marker_commands[6].first = 0xE7000000;
                position_marker_commands[6].second = 0;
                gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_marker_commands + 8);
                position_marker_commands[7].first = 0xF5100C00;
                position_marker_commands[7].second = 0;
                gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_marker_commands + 9);
                position_marker_commands[8].first = 0xF2000000;
                position_marker_commands[8].second = 0x5C020;
                gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_marker_commands + 10);
                position_marker_commands[9].first = 0xE200001C;
                position_marker_commands[9].second = 0x504240;
                gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_marker_commands + 11);
                position_marker_commands[10].first = 0xFCFF9BFF;
                position_marker_commands[10].second = 0xFF34FE7F;
                gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_marker_commands + 12);
                position_marker_commands[11].first = 0xFB000000;
                selection_alpha = (u8)*(s32 *)side_alpha;
                position_marker_commands[11].second = selection_alpha;
                leader_marker_column = position - 3 * leader_column_group;
                leader_projection_work = position - leader_layer * 9;
                leader_marker_row = leader_projection_work / 3;
                leader_marker_layer_offset = leader_layer * 0xA;
                leader_column_y = leader_marker_column * 6;
                leader_column_y += 0xC;
                leader_marker_y = leader_origin_y + leader_column_y + (leader_marker_row * 0xF) + leader_marker_layer_offset;
                marker_top = leader_marker_y - 0x16;
                leader_column_x = leader_marker_column * 0x13 - 0x2C;
                leader_marker_x = (leader_origin_x - leader_column_x) + (leader_marker_row * 0xA) + leader_marker_layer_offset;
                leader_marker_left = leader_marker_x + 0xC;
                if (g_map_unit_ptrs[*squad_index]->flags & 0x80) {
                    func_001356A0(leader_marker_left, marker_top,
                                  leader_marker_x + 0x16, leader_marker_y - 0xD, 8, 0);
                } else {
                    func_001356A0(leader_marker_left, marker_top,
                                  leader_marker_x + 0x14, leader_marker_y - 0xD, 0, 0);
                }
                position_marker_restore = gTitleCardDisplayListCursor;
                gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_marker_restore + 1);
                position_marker_restore->first = 0xE7000000;
                gTitleCardDisplayListCursor = (CombatDrawCommand *)(position_marker_restore + 2);
                position_marker_restore->second = 0;
                position_marker_restore[1].first = 0xE3001001;
                position_marker_restore[1].second = 0x8000;
            }
        }
        second_squad = screen->second_squad;
        if (squad != second_squad && D_801ED5C8 != -1) {
            formation_origin = (const FormationOrigin *)&D_801F0B78;
            formation_flags = screen->second_formation_flags;
            vertical_offsets = screen->second_vertical_offsets;
            comparison_slot = &D_801F0D7C;
            squad_index = &D_801ED5C8;
            side_selection_slot = &D_801ED5B4;
            squad = second_squad;
            offset_direction = &screen->second_offset_direction;
            side_alpha = &D_801F3684;
            goto draw_side;
        }
        slot_index = D_801ED5B0;
        if ((slot_index >= 0) || (D_801ED5B4 >= 0)) {
            u32 initial_texture_mode = 0xE3000C00;
            u32 marker_render_mode = 0xE200001C;
            u32 marker_render_flags = 0x504240;
            u32 marker_combine = 0xFCFF9BFF;
            u32 marker_combine_parameters = 0xFF34FE7F;
            u32 marker_load_tile = 0xF5000100;
            u32 marker_palette_extent = 0x0703C000;
            u32 marker_lookup_mode = 0xE3001001;
            u32 enable_marker_texture = 0xD7000002;
            u32 marker_texture_scale = 0x80008000;
            u32 marker_image_extent = 0x0707F800;
            u32 marker_render_tile = 0xF5400200;

            marker_work.commands = gTitleCardDisplayListCursor;
            gTitleCardDisplayListCursor = marker_work.commands + 1;
            marker_work.commands[0].first = 0xE7000000;
            marker_work.commands[0].second = 0;
            gTitleCardDisplayListCursor = marker_work.commands + 2;
            marker_work.commands[1].first = 0xFA000000;
            marker_work.commands[1].second = -1;
            gTitleCardDisplayListCursor = marker_work.commands + 3;
            marker_work.commands[2].first = initial_texture_mode;
            marker_work.commands[2].second = 0;
            gTitleCardDisplayListCursor = marker_work.commands + 4;
            marker_work.commands[3].first = marker_render_mode;
            marker_work.commands[3].second = marker_render_flags;
            gTitleCardDisplayListCursor = marker_work.commands + 5;
            marker_work.commands[4].first = marker_combine;
            marker_work.commands[4].second = marker_combine_parameters;
            gTitleCardDisplayListCursor = marker_work.commands + 6;
            marker_work.commands[5].first = 0xFD100000;
            marker_work.commands[5].second = (u32)D_80212518;
            gTitleCardDisplayListCursor = marker_work.commands + 7;
            marker_work.commands[6].first = 0xE8000000;
            marker_work.commands[6].second = 0;
            gTitleCardDisplayListCursor = marker_work.commands + 8;
            marker_work.commands[7].first = marker_load_tile;
            marker_work.commands[7].second = 0x07000000;
            gTitleCardDisplayListCursor = marker_work.commands + 9;
            marker_work.commands[8].first = 0xE6000000;
            marker_work.commands[8].second = 0;
            gTitleCardDisplayListCursor = marker_work.commands + 10;
            marker_work.commands[9].first = 0xF0000000;
            marker_work.commands[9].second = marker_palette_extent;
            gTitleCardDisplayListCursor = marker_work.commands + 11;
            marker_work.commands[10].first = 0xE7000000;
            marker_work.commands[10].second = 0;
            gTitleCardDisplayListCursor = marker_work.commands + 12;
            marker_work.commands[11].first = marker_lookup_mode;
            marker_work.commands[11].second = 0x8000;
            gTitleCardDisplayListCursor = marker_work.commands + 13;
            marker_work.commands[12].first = enable_marker_texture;
            marker_work.commands[12].second = marker_texture_scale;
            gTitleCardDisplayListCursor = marker_work.commands + 14;
            marker_work.commands[13].first = 0xFD500000;
            marker_work.commands[13].second = (u32)D_80212410;
            gTitleCardDisplayListCursor = marker_work.commands + 15;
            marker_work.commands[14].first = 0xF5500000;
            marker_work.commands[14].second = 0x07000000;
            gTitleCardDisplayListCursor = marker_work.commands + 16;
            marker_work.commands[15].first = 0xE6000000;
            marker_work.commands[15].second = 0;
            gTitleCardDisplayListCursor = marker_work.commands + 17;
            marker_work.commands[16].first = 0xF3000000;
            marker_work.commands[16].second = marker_image_extent;
            gTitleCardDisplayListCursor = marker_work.commands + 18;
            marker_work.commands[17].first = 0xE7000000;
            marker_work.commands[17].second = 0;
            gTitleCardDisplayListCursor = marker_work.commands + 19;
            marker_work.commands[18].first = marker_render_tile;
            marker_work.commands[18].second = 0;
            gTitleCardDisplayListCursor = marker_work.commands + 20;
            marker_work.commands[19].first = 0xF2000000;
            marker_work.commands[19].second = 0x3C07C;
            if (slot_index >= 0) {
                s32 sx, y0, sy;
                gTitleCardDisplayListCursor = marker_work.commands + 21;
                marker_work.commands[20].first = 0xFB000000;
                marker_work.commands[20].second = (u8)D_801F3678;
                grid_origin_x = ((FormationOrigin *)&D_801F0B94)->x;
                marker_work.origin_y = D_801F0B98;
                grid_origin_x += 0x24;
                sx = grid_origin_x - (slot_index % 3) * 19 + ((slot_index % 9) / 3) * 10 + (slot_index / 9) * 10;
                y0 = marker_work.origin_y + (slot_index % 3) * 6 - 2;
                sy = y0 + ((slot_index % 9) / 3) * 15 + (slot_index / 9) * 10 - 0x18;
                marker_top = sy - (D_801F3A48 & 0xF);
                func_001356A0(sx + 0xE, marker_top, sx + 0x1C, marker_top + 0x12, 0, 0xE);
            }
            second_selection_slot = D_801ED5B4;
            if (second_selection_slot >= 0) {
                u32 color_alpha;
                s32 sx, y0, sy;

                slot_index = second_selection_slot;
                second_marker_color = gTitleCardDisplayListCursor;
                color_alpha = (u8) D_801F3684;
                second_marker_color->first = 0xFB000000;
                second_marker_color->second = color_alpha;
                grid_origin_x = D_801F0B78;
                marker_work.origin_y = D_801F0B7C;
                gTitleCardDisplayListCursor = (CombatDrawCommand *)(second_marker_color + 1);
                grid_origin_x += 0x24;
                sx = grid_origin_x - (slot_index % 3) * 19 + ((slot_index % 9) / 3) * 10 + (slot_index / 9) * 10;
                y0 = marker_work.origin_y + (slot_index % 3) * 6 - 2;
                sy = y0 + ((slot_index % 9) / 3) * 15 + (slot_index / 9) * 10 - 0x18;
                marker_top = sy - (D_801F3A48 & 0xF);
                func_001356A0(sx + 0xE, marker_top, sx + 0x1C, marker_top + 0x12, 0, 0xE);
            }
            final_color = gTitleCardDisplayListCursor;
            gTitleCardDisplayListCursor = (CombatDrawCommand *)(final_color + 1);
            final_color->first = 0xFB000000;
            final_color->second = 0xFF;
        }
    }
}
