/*
 * Project a route segment through the map camera and clip it to the depth
 * limit and 320 by 240 viewport. Store the endpoints and advance the line's
 * animation phase for drawing.
 */
#include "game/scenario_loader_165fc0.h"
#include "game/stage_map_camera_pointer.h"
#include "game/camera_f63_view.h"
#include "game/boot_euler_matrix.h"
typedef double f64;
#include "common/types.h"

f32 func_0002d3e0(f32 y, f32 x);
void func_000f6b10(void *camera, f32 *point, f32 *x, f32 *y);

typedef struct {
    s32 phase, x0, y0, x1, y1;
} ScenarioLine;
extern ScenarioLine D_8021ED60[];

static inline void store_clipped_line(s32 left_x, s32 left_y, s32 right_x, s32 right_y, u8 index)
{
    s32 next_phase;
    D_8021ED60[index].x0 = left_x;
    D_8021ED60[index].y0 = left_y;
    D_8021ED60[index].x1 = right_x;
    D_8021ED60[index].y1 = right_y;
    next_phase = D_8021ED60[index].phase + 4;
    D_8021ED60[index].phase = next_phase;
    if (next_phase >= 0x50) {
        D_8021ED60[index].phase = 0;
    }
}
static inline f32 intersect_sum(f32 base, f32 offset) { return base + offset; }

static inline s32 bounds_direct(float x) { return (x < 0.0f) | (320.0f < x); }

void func_0016A56C(f32 start_x, f32 start_z, f32 start_y, f32 end_x, f32 end_z, f32 end_y, u8 index)
{
    /* The near-plane and viewport passes reuse these float intermediates.
     * Single-iteration scopes preserve KMC scheduling and allocation at the clip edges. */
    f32 slope;
    f32 depth_or_y, edge_product;
    f32 camera_output_x;
    f32 right_intercept_y;
    f32 point[3];
    f32 projected_start_x;
    f32 projected_start_y;
    f32 projected_end_x;
    f32 projected_end_y;
    f32 viewport_start_y;
    f32 second_y;
    f32 start_input_y;
    f32 end_input_y;
    f32 viewport_end_y;
    f32 second_x;
    f32 start_base_y;
    f32 end_base_y;
    f32 viewport_end_x;
    f32 first_y;
    f32 start_base_x;
    f32 projection_angle;
    f32 first_x;
    f32 half_fov;
    f32 camera_depth_sine;
    f32 intersection_y_or_dx;
    f32 both_left_y;
    f32 viewport_dy;
    f32 clipped_second_x;

    f64 quarter_turn;
    CamF63 *camera;
    u8 visible;

    s32 screen_x1;
    s32 screen_y0;
    s32 screen_y1;
    s32 screen_x0;
    f32 pitch, delta_y, delta_z;

    point[0] = start_x;
    point[2] = start_z;
    point[1] = start_y;
    func_000f6b10(D_8018F58C, &point[0], &projected_start_x, &projected_start_y);
    point[0] = end_x;
    point[2] = end_z;
    point[1] = end_y;
    func_000f6b10(D_8018F58C, &point[0], &projected_end_x, &projected_end_y);
    screen_x0 = (s32)projected_start_x;
    screen_y0 = (s32)projected_start_y;
    screen_x1 = (s32)projected_end_x;
    screen_y1 = (s32)projected_end_y;
    half_fov = (f32)(((f64)(D_8018F58C->fov / 2.0f) * 3.141592653589793) / 180.0);
    delta_y = D_8018F58C->eye[2] - D_8018F58C->at[2];
    delta_z = D_8018F58C->eye[1] - D_8018F58C->at[1];
    pitch = func_0002d3e0(delta_y, delta_z);
    quarter_turn = 1.5707963267948966;
    projection_angle =
        (f32)((quarter_turn - (f64)(f32)(quarter_turn - (f64)(f32)pitch)) - (f64)half_fov);
    camera = D_8018F58C;
    camera_depth_sine = camera->eye[1] * sinf(projection_angle);
    depth_or_y =
        (f32)((f64)(D_8018F58C->eye[2] - (camera_depth_sine / func_00020bf0(projection_angle))) +
              2.0);
    if (depth_or_y < start_z) {
        if (depth_or_y < end_z) {
            D_8021ED60[index].y0 = 240;
            D_8021ED60[index].y1 = 240;
            return;
        }
        {
            f32 horizontal_span, vertical_span, depth_span, depth_cut, sample_x;
            horizontal_span = start_x - end_x;
            depth_span = start_z - end_z;
            slope = horizontal_span / depth_span;
            depth_cut = depth_or_y - end_z;
            vertical_span = start_y - end_y;
            intersection_y_or_dx = vertical_span * depth_cut;
            intersection_y_or_dx = intersection_y_or_dx / depth_span;
            sample_x = slope * depth_cut;
            camera_output_x = end_x + sample_x;
            intersection_y_or_dx = intersect_sum(end_y, intersection_y_or_dx);
            point[2] = depth_or_y;
            point[0] = camera_output_x;
            point[1] = intersection_y_or_dx;
        }
        func_000f6b10(D_8018F58C, &point[0], &projected_start_x, &projected_start_y);
        screen_x0 = (s32)projected_start_x;
        screen_y0 = (s32)projected_start_y;
    } else if (depth_or_y < end_z) {
        {
            f32 horizontal_span, vertical_span, depth_span, depth_cut, sample_x;
            horizontal_span = end_x - start_x;
            depth_span = end_z - start_z;
            slope = horizontal_span / depth_span;
            vertical_span = end_y - start_y;
            depth_cut = depth_or_y - start_z;
            intersection_y_or_dx = vertical_span * depth_cut;
            intersection_y_or_dx = intersection_y_or_dx / depth_span;
            sample_x = slope * depth_cut;
            camera_output_x = start_x + sample_x;
            intersection_y_or_dx = intersect_sum(start_y, intersection_y_or_dx);
            point[2] = depth_or_y;
            point[0] = camera_output_x;
            point[1] = intersection_y_or_dx;
        }
        func_000f6b10(D_8018F58C, &point[0], &projected_end_x, &projected_end_y);
        screen_x1 = (s32)projected_end_x;
        screen_y1 = (s32)projected_end_y;
    }

    if (((u32)screen_x0 > 320U) || (screen_y0 < 0) || (screen_y0 > 240)) {
        if (((u32)screen_x1 > 320U) || (screen_y1 < 0) || (screen_y1 > 240)) {
            viewport_end_x = (f32)screen_x1;
            camera_output_x = (f32)screen_x0;
            intersection_y_or_dx = viewport_end_x - camera_output_x;
            viewport_end_y = (f32)screen_y1;
            do {
                viewport_start_y = (f32)screen_y0;
            } while (0);
            viewport_dy = viewport_end_y - viewport_start_y;
            if (intersection_y_or_dx != 0.0f)
                slope = viewport_dy / intersection_y_or_dx;
            else
                slope = viewport_dy;
            if (screen_x0 < 0) {
                edge_product = slope * camera_output_x;
                depth_or_y = viewport_start_y - edge_product;
                if (viewport_dy != 0.0f)
                    slope = intersection_y_or_dx / viewport_dy;
                else
                    slope = intersection_y_or_dx;
                if (depth_or_y < 0.0f) {
                    camera_output_x = camera_output_x - slope * viewport_start_y;
                    if (bounds_direct(camera_output_x)) {
                        D_8021ED60[index].x0 = 0;
                        D_8021ED60[index].x1 = 0;
                        return;
                    }
                    depth_or_y = 0.0f;
                    visible = 1;
                } else if (depth_or_y > 240.0f) {
                    camera_output_x = slope * (f32)(240 - screen_y1) + viewport_end_x;
                    if (bounds_direct(camera_output_x)) {
                        D_8021ED60[index].x0 = 0;
                        D_8021ED60[index].x1 = 0;
                        return;
                    }
                    depth_or_y = 240.0f;
                    visible = 1;
                } else {
                    camera_output_x = 0.0f;
                    visible = 1;
                }
            } else if (screen_x0 > 320) {
                depth_or_y = slope * (f32)(320 - screen_x1) + viewport_end_y;
                if (viewport_dy != 0.0f)
                    slope = intersection_y_or_dx / viewport_dy;
                else
                    slope = intersection_y_or_dx;
                if (depth_or_y < 0.0f) {
                    camera_output_x = viewport_end_x - slope * viewport_end_y;
                    if (bounds_direct(camera_output_x)) {
                        D_8021ED60[index].x0 = 0;
                        D_8021ED60[index].x1 = 0;
                        return;
                    }
                    depth_or_y = 0.0f;
                    visible = 1;
                } else if (!(depth_or_y > 240.0f)) {
                    camera_output_x = 320.0f;
                    visible = 1;
                } else {
                    camera_output_x = slope * (f32)(240 - screen_y1) + viewport_end_x;
                    if (bounds_direct(camera_output_x)) {
                        D_8021ED60[index].x0 = 0;
                        D_8021ED60[index].x1 = 0;
                        return;
                    }
                    depth_or_y = 240.0f;
                    visible = 1;
                }
            } else if (screen_y0 < 0) {
                if (viewport_dy != 0.0f)
                    slope = intersection_y_or_dx / viewport_dy;
                else
                    slope = intersection_y_or_dx;
                edge_product = slope * viewport_end_y;
                camera_output_x = viewport_end_x - edge_product;
                if (bounds_direct(camera_output_x)) {
                    D_8021ED60[index].x0 = 0;
                    D_8021ED60[index].x1 = 0;
                    return;
                }
                depth_or_y = 0.0f;
                visible = 1;
            } else {
                if (viewport_dy != 0.0f)
                    slope = intersection_y_or_dx / viewport_dy;
                else
                    slope = intersection_y_or_dx;
                camera_output_x = slope * (f32)(240 - screen_y1) + viewport_end_x;
                if (bounds_direct(camera_output_x)) {
                    D_8021ED60[index].x0 = 0;
                    D_8021ED60[index].x1 = 0;
                    return;
                }
                depth_or_y = 240.0f;
                visible = 1;
            }
            if ((u8)visible) {
                first_x = (f32)screen_x0;
                second_x = (f32)screen_x1;
                intersection_y_or_dx = first_x - second_x;
                first_y = (f32)screen_y0;
                second_y = (f32)screen_y1;
                viewport_dy = first_y - second_y;
                if (intersection_y_or_dx != 0.0f)
                    slope = viewport_dy / intersection_y_or_dx;
                else
                    slope = viewport_dy;
                if (screen_x1 < 0) {
                    edge_product = slope * second_x;
                    both_left_y = second_y - edge_product;
                    if (viewport_dy != 0.0f)
                        slope = intersection_y_or_dx / viewport_dy;
                    else
                        slope = intersection_y_or_dx;
                    screen_y1 = 0;
                    if (both_left_y < 0.0f) {
                        edge_product = slope * second_y;
                        clipped_second_x = second_x - edge_product;
                        screen_x1 = (s32)clipped_second_x;
                    } else if (!(both_left_y > 240.0f)) {
                        screen_y1 = (s32)both_left_y;
                        screen_x1 = 0;
                    } else {
                        goto both_end_bottom;
                    }
                } else if (screen_x1 > 320) {
                    right_intercept_y = (slope * (f32)(320 - screen_x0)) + first_y;
                    if (viewport_dy != 0.0f)
                        slope = intersection_y_or_dx / viewport_dy;
                    else
                        slope = intersection_y_or_dx;
                    screen_y1 = 0;
                    if (right_intercept_y < 0.0f) {
                        edge_product = slope * first_y;
                        clipped_second_x = first_x - edge_product;
                        screen_x1 = (s32)clipped_second_x;
                    } else if (!(right_intercept_y > 240.0f)) {
                        screen_y1 = (s32)right_intercept_y;
                        screen_x1 = 320;
                    } else {
                        goto both_end_bottom;
                    }
                } else {
                    if (screen_y1 < 0) {
                        if (viewport_dy != 0.0f)
                            slope = intersection_y_or_dx / viewport_dy;
                        else
                            slope = intersection_y_or_dx;
                        edge_product = slope * first_y;
                        do {
                            clipped_second_x = first_x - edge_product;
                        } while (0);
                        screen_y1 = 0;
                    } else {
                        if (viewport_dy != 0.0f)
                            slope = intersection_y_or_dx / viewport_dy;
                        else
                            slope = intersection_y_or_dx;
                    both_end_bottom:
                        do {
                            clipped_second_x = (slope * (f32)(240 - screen_y0)) + first_x;
                        } while (0);
                        screen_y1 = 240;
                    }
                    screen_x1 = (s32)clipped_second_x;
                }
                screen_x0 = (s32)camera_output_x;
                screen_y0 = (s32)depth_or_y;
            }
        } else {
            do {
                start_base_x = (f32)screen_x1;
            } while (0);
            camera_output_x = (f32)screen_x0;
            intersection_y_or_dx = start_base_x - camera_output_x;
            do {
                start_base_y = (f32)screen_y1;
            } while (0);
            do {
                start_input_y = (f32)screen_y0;
            } while (0);
            viewport_dy = start_base_y - start_input_y;
            if (intersection_y_or_dx != 0.0f)
                slope = viewport_dy / intersection_y_or_dx;
            else
                slope = viewport_dy;
            if (screen_x0 < 0) {
                edge_product = slope * camera_output_x;
                depth_or_y = start_input_y - edge_product;
                if (viewport_dy != 0.0f)
                    slope = intersection_y_or_dx / viewport_dy;
                else
                    slope = intersection_y_or_dx;
                if (depth_or_y < 0.0f) {
                    edge_product = slope * start_input_y;
                    camera_output_x = camera_output_x - edge_product;
                    screen_x0 = (s32)camera_output_x;
                    screen_y0 = 0;
                } else if (!(depth_or_y > 240.0f)) {
                    screen_y0 = (s32)depth_or_y;
                    screen_x0 = 0;
                } else {
                    camera_output_x = (slope * (f32)(240 - screen_y1)) + start_base_x;
                    screen_x0 = (s32)camera_output_x;
                    screen_y0 = 240;
                }
            } else if (screen_x0 > 320) {
                depth_or_y = (slope * (f32)(320 - screen_x1)) + start_base_y;
                if (viewport_dy != 0.0f)
                    slope = intersection_y_or_dx / viewport_dy;
                else
                    slope = intersection_y_or_dx;
                if (!(depth_or_y < 0.0f)) {
                    if (!(depth_or_y > 240.0f)) {
                        screen_y0 = (s32)depth_or_y;
                        screen_x0 = 320;
                    } else {
                        camera_output_x = (slope * (f32)(240 - screen_y1)) + start_base_x;
                        screen_x0 = (s32)camera_output_x;
                        screen_y0 = 240;
                    }
                } else {
                    edge_product = slope * start_base_y;
                    camera_output_x = start_base_x - edge_product;
                    screen_x0 = (s32)camera_output_x;
                    screen_y0 = 0;
                }
            } else if (screen_y0 < 0) {
                if (viewport_dy != 0.0f)
                    slope = intersection_y_or_dx / viewport_dy;
                else
                    slope = intersection_y_or_dx;
                edge_product = slope * start_base_y;
                camera_output_x = start_base_x - edge_product;
                screen_x0 = (s32)camera_output_x;
                screen_y0 = 0;
            } else {
                if (viewport_dy != 0.0f)
                    slope = intersection_y_or_dx / viewport_dy;
                else
                    slope = intersection_y_or_dx;
                camera_output_x = (slope * (f32)(240 - screen_y1)) + start_base_x;
                screen_x0 = (s32)camera_output_x;
                screen_y0 = 240;
            }
        }
    } else if (screen_x1 < 0 || screen_x1 > 320 || screen_y1 < 0 || screen_y1 > 240) {
        viewport_end_x = (f32)screen_x0;
        camera_output_x = (f32)screen_x1;
        intersection_y_or_dx = viewport_end_x - camera_output_x;
        end_base_y = (f32)screen_y0;
        end_input_y = (f32)screen_y1;
        viewport_dy = end_base_y - end_input_y;
        if (intersection_y_or_dx != 0.0f)
            slope = viewport_dy / intersection_y_or_dx;
        else
            slope = viewport_dy;
        if (screen_x1 < 0) {
            depth_or_y = end_input_y - (slope * camera_output_x);
            if (viewport_dy != 0.0f)
                slope = intersection_y_or_dx / viewport_dy;
            else
                slope = intersection_y_or_dx;
            screen_y1 = 0;
            if (depth_or_y < 0.0f) {
                camera_output_x = camera_output_x - (slope * end_input_y);
                screen_x1 = (s32)camera_output_x;
            } else if (!(depth_or_y > 240.0f)) {
                screen_y1 = (s32)depth_or_y;
                screen_x1 = 0;
            } else {
                goto end_bottom;
            }
        } else if (screen_x1 > 320) {
            depth_or_y = (slope * (f32)(320 - screen_x0)) + end_base_y;
            if (viewport_dy != 0.0f)
                slope = intersection_y_or_dx / viewport_dy;
            else
                slope = intersection_y_or_dx;
            screen_y1 = 0;
            if (depth_or_y < 0.0f) {
                camera_output_x = viewport_end_x - (slope * end_base_y);
                screen_x1 = (s32)camera_output_x;
            } else if (!(depth_or_y > 240.0f)) {
                screen_y1 = (s32)depth_or_y;
                screen_x1 = 320;
            } else {
                goto end_bottom;
            }
        } else {
            if (screen_y1 < 0) {
                if (viewport_dy != 0.0f)
                    slope = intersection_y_or_dx / viewport_dy;
                else
                    slope = intersection_y_or_dx;
                do {
                    camera_output_x = viewport_end_x - (slope * end_base_y);
                } while (0);
                screen_y1 = 0;
            } else {
                if (viewport_dy != 0.0f)
                    slope = intersection_y_or_dx / viewport_dy;
                else
                    slope = intersection_y_or_dx;
            end_bottom:
                do {
                    camera_output_x = (slope * (f32)(240 - screen_y0)) + viewport_end_x;
                } while (0);
                screen_y1 = 240;
            }
            screen_x1 = (s32)camera_output_x;
        }
        store_clipped_line(screen_x0, screen_y0, screen_x1, screen_y1, index);
        return;
    }

    store_clipped_line(screen_x0, screen_y0, screen_x1, screen_y1, index);
}
