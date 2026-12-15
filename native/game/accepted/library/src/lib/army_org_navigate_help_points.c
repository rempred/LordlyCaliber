/*
 * Handle directional input, help selection and cancel for MenuPointList.
 * Rank enabled points in the requested direction by distance and angle.
 */
#include "game/army_org_list_cursor.h"

typedef struct {
    s16 x, y;
    s16 field_04;
} MenuPoint;

typedef struct {
    MenuPoint *points;
    s16 x, y;
    u8 disabled[48];
    s32 count;
    s32 selected;
} MenuPointList;

extern float func_0002d3b0(float ratio);
extern double __builtin_fabs(double);
extern float __builtin_sqrtf(float);

static inline float point_angle(s16 along, s16 across, float abs_along, float abs_across, double pi)
{
    if (along == 0) {
        return 90.0f;
    }
    if (across == 0) {
        return 0.0f;
    }
    return func_0002d3b0(abs_across / abs_along) * 180.0f / pi;
}

s32 func_000c4eb4(MenuPointList *list)
{
    s16 x;
    s16 y;
    s16 best_across;
    s32 original_index;
    s32 selected_index;
    s32 result;
    s32 active_index;
    s32 direction, index;
    u16 buttons;
    MenuPoint *point;
    float best_distance;
    double pi;

    best_distance = 9999999.0f;
    direction = 0;
    active_index = list->selected;
    best_across = 999;
    buttons = D_800E8700;
    point = &list->points[active_index];
    selected_index = active_index;
    result = 0;
    x = point->x;
    y = point->y;
    original_index = selected_index;

    if (buttons & 0x200) {
        direction = 1;
    } else if (buttons & 0x100) {
        direction = 2;
    } else if (buttons & 0x800) {
        direction = 3;
    } else if (buttons & 0x400) {
        direction = 4;
    } else if (buttons & 0x8000) {
        result = 1;
    } else if (buttons & 0x4000) {
        result = 2;
    }

    if (direction) {
        for (index = 0; index < list->count; index++) {
            s32 valid = direction, better;
            s16 dx, dy;
            u16 px, py;
            float along, across, angle, distance;

            pi = 3.141592;
            if (list->disabled[index]) {
                continue;
            }
            point = &list->points[index];
            py = point->y;
            px = point->x;
            dy = py - y;
            dx = px - x;
            if (valid < 3) {
                along = __builtin_fabs((double)dx);
                distance = __builtin_fabs(__builtin_sqrtf((float)(dx * dx + dy * dy)));
                across = __builtin_fabs((double)dy);
                angle = point_angle(dx, dy, along, across, pi);
                if (direction == 1) {
                    if ((s16)px >= x) {
                        valid = 0;
                    }
                } else if ((s16)px <= x) {
                    valid = 0;
                }
                if (angle > 0.0f) {
                    distance *= angle / 12.5f + 1.0f;
                }
            } else {
                along = __builtin_fabs((double)dy);
                distance = __builtin_fabs(__builtin_sqrtf((float)(dx * dx + dy * dy)));
                across = __builtin_fabs((double)dx);
                angle = point_angle(dy, dx, along, across, pi);
                if (direction == 3) {
                    if ((s16)py >= y) {
                        valid = 0;
                    }
                } else if ((s16)py <= y) {
                    valid = 0;
                }
                if ((angle > 0.0f) & (along < 10.0f)) {
                    distance *= angle / 15.0f + 1.0f;
                }
            }
            if (valid) {
                better = 0;
                if (distance < best_distance ||
                    (distance == best_distance && across < (float)best_across)) {
                    better = 1;
                }
                if (better) {
                    best_distance = distance;
                    selected_index = index;
                    best_across = across;
                }
            }
        }
        list->selected = list->selected == original_index ? selected_index : original_index;
    }
    return result;
}
