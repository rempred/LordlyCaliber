#include "common/types.h"
#include "game/map_unit.h"
#include "game/panel_constructor.h"
#include "game/boot_euler_matrix.h"
#include "game/runtime_unit_source.h"
#include "game/ovl03_terrain_height.h"
#include "game/scenario_loader_165fc0.h"
#include "game/camera_f63_view.h"

typedef float f32;
typedef double f64;
typedef f32 PanelSpan[2]; /* left, width */

extern u8 D_800E7AB9[];
extern u8 D_8018F481;
extern CamF63 *D_8018F58C;
extern u8 D_801951B0[];
extern u8 D_801E8564[];
extern s32 D_801F0DE0;
extern s32 D_801F3610;
extern s32 D_801F3658, D_801F36C4[];
extern u8 D_80214A60;
extern s8 *D_80214A70[];
extern s8 *D_80214ADC;
extern s8 *D_80214AE0;
extern s8 D_80214C80[];
extern u8 D_80214EB9;
extern u8 D_8021ED53;
extern u8 D_8021ED50[];
extern Panel *D_80220E60[];
extern PanelSpan D_80220E70[];
extern f32 D_80220E88[];
extern f32 D_80220E98[][3];
extern s8 *D_80220EBC[];
extern s32 D_80220EC8[];
extern s32 D_80220ED4[];
extern s32 D_80220EE0;
extern s32 D_80220EE4;
extern s32 D_80220EE8[];
extern s32 D_80220EF4;

int func_0005148c(void *);
Panel *func_0005219c(Panel *, s16, s16, s16, s16);
void func_000f6b10(void *, float *, float *, float *);
int func_0013A268(float, float);

#define PANEL_SPAN(offset) (*(PanelSpan *)((u8 *)D_80220E70 + (offset)))
#define PANEL_WORD(type, base, offset) (*((type *)((offset) + (u32)(base))))
#define PANEL_POINT(base) ((f32 *)((base) + 0x28))

#define CHOOSE_PANEL_STEP(step, angle, x, other_x)                                                 \
    {                                                                                              \
        if ((step) == 0) {                                                                         \
            if ((x) < (other_x)) {                                                                 \
                if (((u32)(angle) - 91U) < 179U) {                                                 \
                    (step) = 10;                                                                   \
                } else {                                                                           \
                    (step) = -10;                                                                  \
                }                                                                                  \
            } else if (((u32)(angle) - 91U) < 179U) {                                              \
                (step) = -10;                                                                      \
            } else {                                                                               \
                (step) = 10;                                                                       \
            }                                                                                      \
        }                                                                                          \
    }

#define NEXT_PANEL_ANGLE(angle, step) ((angle) > 360 ? 10 : ((angle) < 0 ? 350 : (angle) + (step)))

#define OPEN_PANEL()                                                                               \
    {                                                                                              \
        Panel *opened;                                                                             \
        opened = panel_create(0U, 0U, func_001677A8, (s16)(s32)*left, (s16)(s32)*top,              \
                              (s16)(s32)(*left + *width), (s16)(s32)(*top + panel_height));        \
        *panels = opened;                                                                          \
        func_00167AC0(opened, *label_text, *label_kind | index);                                   \
        *panel_state = 1;                                                                          \
        func_00167B80(0x4000U, (struct Node165 *)*panels);                                         \
    }

void func_00165FC0(void)
{
    f32 point[3];
    f32 projected_x, projected_y, coordinate, *dest_x, *saved_point;
    MapUnit *selected_unit, *referenced_unit;
    CamF63 *camera;
    u8 *terrain_point_base, *projection_point_base, *slot_base, *terrain;
    s32 span_byte_offset, word_byte_offset, slot_plus_one;
    s32 *panel_angle;
    s8 **label_text;
    s32 *label_kind;
    s32 point_byte_offset;
    s32 last_word_byte_offset, last_slot_plus_one, index;
    u8 label_code;

    Panel **panels, *initial_panel, *closing_panel;
    PanelSpan *spans;
    f32 *tops, *top, *left, *width;
    s32 *angles, *steps, *overlap_mask;
    s8 *panel_state, state;
    u8 on_screen;
    s32 next_counter, left_bound;
    f32 panel_top, panel_left, measured_width;
    f32 final_left, final_top, first_left, first_top, other_left, other_top;
    f32 initial_left_base, initial_first_top, initial_top_base;
    f32 visible_left_base, visible_first_top, visible_top_base;
    f32 hidden_left_base, hidden_first_top, hidden_top_base;

    f64 radians_per_degree;
    f32 panel_height, half_span_divisor, panel_inset, marker_radius;

    if (D_801F3658 != -1) {
        D_80220EF4 = D_801F3658;
    }
    do {
        index = 0;
    } while (0);

    half_span_divisor = 2.0f;
    panel_inset = 6.0f;
    panel_height = 18.0f;
    radians_per_degree = 0.01745;
    marker_radius = 4.0f;

    /* The first two words hold signed angle steps. The third records which
     * of those panels overlap the last one. */
    steps = D_80220ED4;
    overlap_mask = steps + 2;
    panels = D_80220E60;
    width = &D_80220E70[0][1];
    top = D_80220E88;

    left = &D_80220E70[0][0];
    panel_state = D_80214C80;
    slot_plus_one = 1;
    span_byte_offset = 0;
    word_byte_offset = 0;
    panel_angle = D_80220EC8;
    label_text = D_80220EBC;
    label_kind = D_80220EE8;
    point_byte_offset = 0;

    spans = D_80220E70;

    /* Keep separate strides for the point, span and word arrays. The single-pass
     * scopes preserve KMC register allocation and load scheduling. */
    do {
        angles = D_80220EC8;
        tops = D_80220E88;
        selected_unit = g_map_unit_ptrs[D_801F3658];
        /* The two activation paths share their final state check after optimization. */
        if (D_801F0DE0 == 0x2A) {
            do {
                D_8021ED53 = 1;
                if (index < (s32)selected_unit->field_20) {
                    if (slot_plus_one < (s32)selected_unit->word_24)
                        goto advance_panel;
                    if (*panel_state == -1) {
                        *panel_state = 0;
                    }
                    goto dispatch_panel;
                }
            } while (0);
            break;
        }
        if (D_8021ED53 != 0)
            break;
        if (*(s32 *)((u8 *)D_801F36C4 + word_byte_offset) == -1) {
            state = *panel_state;
            if (state == -1)
                break;
            if (state == 2) {
                *panel_state = -1;
                PANEL_WORD(s32, angles, word_byte_offset) = 0;
                D_8021ED50[slot_plus_one - 1] = 0;
                panels += 1;
            } else {
                *panel_state = 3;
                goto dispatch_panel;
            }
            goto advance_slot;
        } else if (*panel_state == -1) {
            *panel_state = 0;
        }
    dispatch_panel:
        state = *panel_state;
        switch (state) {
        case 0:
            if (D_801F0DE0 != 2) {
                do {
                    slot_base = (u8 *)selected_unit + index;
                    label_code = slot_base[0xBD];
                    if (label_code & 0x80) {
                        *label_text = (s8 *)(((label_code & 0x3F) * 0x24) + D_801951B0);
                        *label_kind = 0x10;
                    } else if (label_code & 0x40) {
                        if ((D_8018F481 == 0x26) &&
                            (referenced_unit = g_map_unit_ptrs[label_code & 0x3F],
                             (referenced_unit->squad_index == 0x1E)) &&
                            !(referenced_unit->flags & MAP_UNIT_FLAG_CLASH_MARK_LO)) {
                            *label_text = (s8 *)D_801E8564;
                        } else {
                            *label_text = map_unit_get_squad_leader_or_first_member(
                                g_map_unit_ptrs[selected_unit->bytes_bb[index + 2] & 0x3F]);
                        }
                        *label_kind = 0x20;
                    } else {
                        terrain_point_base = (u8 *)selected_unit + point_byte_offset;
                        if (func_0013A268(PANEL_POINT(terrain_point_base)[0],
                                          PANEL_POINT(terrain_point_base)[2]) != 0) {
                            if (selected_unit->unit_kind == 1) {
                                terrain = D_800E7AB9;
                                if ((PANEL_POINT(terrain_point_base)[1] -
                                     func_000F3428(*terrain, PANEL_POINT(terrain_point_base)[0],
                                                   PANEL_POINT(terrain_point_base)[2])) > 0.0f) {
                                    if ((PANEL_POINT(terrain_point_base)[1] -
                                         func_000F3428(*terrain, PANEL_POINT(terrain_point_base)[0],
                                                       PANEL_POINT(terrain_point_base)[2])) >=
                                        0.3f) {
                                        goto use_height_label;
                                    }
                                    goto use_default_label;
                                }
                                if (-(PANEL_POINT(terrain_point_base)[1] -
                                      func_000F3428(*terrain, PANEL_POINT(terrain_point_base)[0],
                                                    PANEL_POINT(terrain_point_base)[2])) >= 0.3f) {
                                use_height_label:
                                    *label_text = D_80214AE0;
                                } else {
                                    goto use_default_label;
                                }
                            } else {
                            use_default_label:
                                *label_text = D_80214ADC;
                            }
                        } else {
                            *label_text = D_80214A70[slot_base[0xBD]];
                        }
                        *label_kind = 0;
                    }
                    projection_point_base = (u8 *)selected_unit + point_byte_offset;
                    camera = D_8018F58C;
                    do {
                        coordinate = PANEL_POINT(projection_point_base)[0];
                    } while (0);
                    saved_point = (f32 *)((u8 *)D_80220E98 + point_byte_offset);
                    dest_x = (f32 *)((u8 *)D_80220E70 + span_byte_offset);
                    saved_point[0] = coordinate;
                    point[0] = coordinate;
                    coordinate = PANEL_POINT(projection_point_base)[1];
                    saved_point[1] = coordinate;
                    point[1] = coordinate;
                    coordinate = PANEL_POINT(projection_point_base)[2];
                    saved_point[2] = coordinate;
                    point[2] = coordinate;
                    func_000f6b10(camera, point, dest_x, top);
                } while (0);
                measured_width = (f32)(func_0005148c(*label_text) + 0x1B);
                *width = measured_width;
                initial_panel = panel_create(
                    0U, 0U, func_001677A8,
                    (s16)(s32)((*left - (measured_width / half_span_divisor)) + panel_inset),
                    (s16)(s32)(*top + 14.0f),
                    (s16)(s32)(*left + (*width / half_span_divisor) + panel_inset),
                    (s16)(s32)(*top + 14.0f + panel_height));
                do {
                    *panels = initial_panel;
                    func_00167AC0(initial_panel, *label_text, *label_kind | index);
                    func_00167B80(0x4000U, (struct Node165 *)*panels);
                    *panel_angle = 0;
                    PANEL_WORD(s32, steps, word_byte_offset) = 0;
                    if (index == 0) {
                        D_80220EE0 = 0;
                        D_80220EE4 = 0x20;
                    }
                } while (0);
                *panel_state += 1;
                initial_left_base = (PANEL_SPAN(span_byte_offset)[0] -
                                     (PANEL_SPAN(span_byte_offset)[1] / half_span_divisor)) +
                                    panel_inset;
                PANEL_SPAN(span_byte_offset)[0] =
                    (f32)(initial_left_base +
                            (((sinf((f32)((f64)*panel_angle * radians_per_degree)) *
                               PANEL_SPAN(span_byte_offset)[1]) /
                              panel_height) *
                             16.0f));
                if (index == 0) {
                    initial_first_top = D_80220E88[0] - panel_height;
                    D_80220E88[0] =
                        (f32)(initial_first_top +
                              (func_00020bf0((f32)((f64)D_80220EC8[0] * radians_per_degree)) *
                               (f32)D_80220EE4));
                } else {
                    initial_top_base = *top - panel_height;
                    *top = (f32)(initial_top_base +
                                 (func_00020bf0((f32)((f64)*panel_angle * radians_per_degree)) *
                                  32.0f));
                }
            }
            goto clear_overlap;
        case 1:
            do {
                func_000f6b10(D_8018F58C, (float *)((u8 *)D_80220E98 + point_byte_offset),
                              &projected_x, &projected_y);
                visible_left_base = (projected_x - (*width / half_span_divisor)) + panel_inset;
                *left = (f32)(visible_left_base +
                              (((sinf((f32)((f64)*panel_angle * radians_per_degree)) * *width) /
                                panel_height) *
                               16.0f));
                if (index == 0) {
                    visible_first_top = projected_y - panel_height;
                    D_80220E88[0] =
                        (f32)(visible_first_top +
                              (func_00020bf0((f32)((f64)D_80220EC8[0] * radians_per_degree)) *
                               (f32)D_80220EE4));
                } else {
                    visible_top_base = projected_y - panel_height;
                    PANEL_WORD(f32, tops, word_byte_offset) =
                        (f32)(visible_top_base +
                              (func_00020bf0((f32)((f64)*panel_angle * radians_per_degree)) *
                               32.0f));
                }
                panel_left = *left;
                if (-*width <= panel_left) {
                    panel_top = *top;
                    if (panel_top >= -18.0f) {
                        if (panel_left < 320.0f) {
                            if (panel_top < 240.0f) {
                                if (D_80214A60 != 0) {
                                    if ((D_80214EB9 & 0x80) && (D_80214EB9 != 0xFF)) {
                                        goto check_panel_mode;
                                    }
                                    goto clear_overlap;
                                }
                                goto close_panel;
                            }
                        }
                    }
                }
            check_panel_mode:
                if ((D_80214A60 == 0) || ((D_80214EB9 & 0xF0) == 0x80)) {
                close_panel:
                    (*panels)->field4C =
                        (s32)((*left + (*width / half_span_divisor)) - marker_radius);
                    (*panels)->field50 = (s32)(*top + panel_inset);
                    (*panels)->field54 =
                        (s32)(*left + (*width / half_span_divisor) + marker_radius);
                    (*panels)->field58 = (s32)(*top + 12.0f);
                    panel_destroy(*panels);
                    *panel_state += 1;
                    if (D_80214A60 == 0) {
                        D_8021ED50[slot_plus_one - 1] = 1;
                    } else {
                        D_8021ED50[slot_plus_one - 1] = 2;
                    }
                    goto clear_overlap;
                } else {
                    panel_destroy(*panels);
                    *panel_state += 1;
                }
            clear_overlap:
                *overlap_mask = 0;
            } while (0);
            break;
        case 2:
            func_000f6b10(D_8018F58C, (float *)((u8 *)D_80220E98 + point_byte_offset), &projected_x,
                          &projected_y);
            hidden_left_base = (projected_x - (*width / half_span_divisor)) + panel_inset;
            *left = (f32)(hidden_left_base +
                          (((sinf((f32)((f64)*panel_angle * radians_per_degree)) * *width) /
                            panel_height) *
                           16.0f));
            if (index == 0) {
                hidden_first_top = projected_y - panel_height;
                D_80220E88[0] = hidden_first_top +
                                (func_00020bf0((f32)((f64)D_80220EC8[0] * radians_per_degree)) *
                                 (f32)D_80220EE4);
            } else {
                hidden_top_base = projected_y - panel_height;
                PANEL_WORD(f32, tops, word_byte_offset) =
                    (f32)(hidden_top_base +
                          (func_00020bf0((f32)((f64)*panel_angle * radians_per_degree)) * 32.0f));
            }
            panel_left = *left;
            on_screen = 0;
            if (-*width <= panel_left) {
                panel_top = *top;
                if (panel_top >= -18.0f) {
                    if (panel_left < 320.0f) {
                        if (panel_top < 240.0f)
                            on_screen = 1;
                    }
                }
            }
            if (on_screen && (D_80214A60 != 0) && (!(D_80214EB9 & 0x80) || (D_80214EB9 == 0xFF)) &&
                D_8021ED50[slot_plus_one - 1] == 0) {
                OPEN_PANEL();
            } else if (on_screen && (D_80214A60 == 2) && D_8021ED50[slot_plus_one - 1] == 1) {
                OPEN_PANEL();
                D_8021ED50[slot_plus_one - 1] = 0;
            } else if (on_screen && (D_80214EB9 == 0xFF) && D_8021ED50[slot_plus_one - 1] == 2) {
                OPEN_PANEL();
                D_8021ED50[slot_plus_one - 1] = 0;
            }
            goto clear_overlap;
        case 3:
            (*panels)->field4C = (s32)((*left + (*width / half_span_divisor)) - marker_radius);
            (*panels)->field50 = (s32)(*top + panel_inset);
            (*panels)->field54 = (s32)(*left + (*width / half_span_divisor) + marker_radius);
            (*panels)->field58 = (s32)(*top + 12.0f);
            closing_panel = *panels;
            panels += 1;
            panel_destroy(closing_panel);
            *panel_state = -1;
            D_8021ED50[slot_plus_one - 1] = 0;
            *panel_angle = 0;
            goto advance_slot;
        default:
            *overlap_mask = 0;
            break;
        }
        if (selected_unit->field_20 == slot_plus_one) {
            if (*panel_state > 0) {
                if (index == 2) {
                    first_left = spans[1][0];
                    other_left = spans[2][0];
                    if ((other_left < (first_left + spans[1][1])) &&
                        (first_left < (other_left + spans[2][1]))) {
                        first_top = D_80220E88[1];
                        other_top = D_80220E88[2];
                        if ((other_top < (first_top + panel_height)) &&
                            (first_top < (other_top + panel_height))) {
                            CHOOSE_PANEL_STEP(overlap_mask[-1], D_80220EC8[1], first_left,
                                              other_left);
                            *overlap_mask |= 1;
                            {
                                s32 *second_angle = &D_80220EC8[1];
                                *second_angle = NEXT_PANEL_ANGLE(*second_angle, overlap_mask[-1]);
                            }
                        }
                    }
                    first_left = spans[0][0];
                    other_left = spans[2][0];
                    if ((other_left < (first_left + spans[0][1])) &&
                        (first_left < (other_left + spans[2][1]))) {
                        first_top = D_80220E88[0];
                        other_top = D_80220E88[2];
                        if ((other_top < (first_top + panel_height)) &&
                            (first_top < (other_top + panel_height))) {
                            CHOOSE_PANEL_STEP(D_80220ED4[0], D_80220EC8[0], first_left, other_left);
                            *overlap_mask |= 2;
                            D_80220EC8[0] = NEXT_PANEL_ANGLE(D_80220EC8[0], overlap_mask[-2]);
                        }
                    }
                    switch (*overlap_mask) {
                    case 1:
                        first_left = spans[0][0];
                        other_left = spans[1][0];
                        if ((other_left < (first_left + spans[0][1])) &&
                            (first_left < (other_left + spans[1][1])) &&
                            (first_top = D_80220E88[0], other_top = D_80220E88[1],
                             (other_top < (first_top + panel_height))) &&
                            (first_top < (other_top + panel_height))) {
                            CHOOSE_PANEL_STEP(overlap_mask[-2], D_80220EC8[0], first_left,
                                              other_left);
                            D_80220EC8[0] = NEXT_PANEL_ANGLE(D_80220EC8[0], D_80220ED4[0]);
                        } else
                            goto reset_first_step;
                        break;
                    case 2:
                        first_left = spans[1][0];
                        other_left = spans[0][0];
                        if ((other_left < (first_left + spans[1][1])) &&
                            (first_left < (other_left + spans[0][1])) &&
                            (first_top = D_80220E88[1], other_top = D_80220E88[0],
                             (other_top < (first_top + panel_height))) &&
                            (first_top < (other_top + panel_height))) {
                            CHOOSE_PANEL_STEP(overlap_mask[-1], D_80220EC8[1], first_left,
                                              other_left);
                            {
                                s32 *second_angle = &D_80220EC8[1];
                                *second_angle = NEXT_PANEL_ANGLE(*second_angle, D_80220ED4[1]);
                            }
                        } else {
                            D_80220ED4[1] = 0;
                        }
                        break;
                    default:
                        first_left = spans[0][0];
                        other_left = spans[1][0];
                        if ((other_left < (first_left + spans[0][1])) &&
                            (first_left < (other_left + spans[1][1])) &&
                            (first_top = D_80220E88[0], other_top = D_80220E88[1],
                             (other_top < (first_top + panel_height))) &&
                            (first_top < (other_top + panel_height))) {
                            CHOOSE_PANEL_STEP(D_80220ED4[0], D_80220EC8[0], first_left, other_left);
                            D_80220EC8[0] = NEXT_PANEL_ANGLE(D_80220EC8[0], D_80220ED4[0]);
                            next_counter = D_80220EE0 + 1;
                            D_80220EE0 = next_counter;
                            if (next_counter >= 0x13) {
                                D_80220EE4 += 1;
                            }
                        } else if (*overlap_mask == 0) {
                            overlap_mask[-2] = 0;
                            overlap_mask[-1] = 0;
                            D_80220EE0 = 0;
                        }
                        break;
                    }
                } else if (index == 1) {
                    first_left = spans[0][0];
                    other_left = spans[1][0];
                    if ((other_left < (first_left + spans[0][1])) &&
                        (first_left < (other_left + spans[1][1]))) {
                        first_top = D_80220E88[0];
                        other_top = D_80220E88[1];
                        if ((other_top < (first_top + panel_height)) &&
                            (first_top < (other_top + panel_height))) {
                            CHOOSE_PANEL_STEP(overlap_mask[-2], D_80220EC8[0], first_left,
                                              other_left);
                            D_80220EC8[0] = NEXT_PANEL_ANGLE(D_80220EC8[0], D_80220ED4[0]);
                            goto align_panel;
                        }
                    }
                reset_first_step:
                    D_80220ED4[0] = 0;
                }
            }
        }
    align_panel:
        if ((*panel_state == 1) && (((u16)(*panels)->field28 == 0) || (D_801F0DE0 == 2) ||
                                    (D_801F3610 != 0) || (D_801F0DE0 == 0x2A))) {
            final_left = *left;
            left_bound = (s32)final_left;
            final_top = *top;
            func_0005219c(*panels, (s16)left_bound, (s16)(s32)final_top,
                          (s16)(s32)(final_left + *width), (s16)(s32)(final_top + panel_height));
        }
    advance_panel:
        panels += 1;

    advance_slot:
        do {
            last_word_byte_offset = word_byte_offset;
            last_slot_plus_one = slot_plus_one;
        } while (0);
        width = (f32 *)((u8 *)width + sizeof(PanelSpan));
        span_byte_offset += sizeof(PanelSpan);
        top += 1;
        word_byte_offset = last_word_byte_offset + sizeof(s32);
        left = (f32 *)((u8 *)left + sizeof(PanelSpan));
        slot_plus_one = last_slot_plus_one + 1;
        panel_state += 1;
        panel_angle += 1;
        index += 1;
        label_text += 1;
        label_kind += 1;
        point_byte_offset += sizeof(point);
    } while (index < 3);
}
