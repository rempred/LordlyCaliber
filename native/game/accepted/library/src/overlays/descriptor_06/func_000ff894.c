#include "game/ovl06_ribbon.h"

float func_0002d3e0(float y, float x);
float func_00020bf0(float radians);
float sinf(float radians);
s32 func_00011170(float coordinate);
extern const double D_801B4C88, D_801B4C90;

/* KMC uses these six values to reserve five unused eight-byte spill slots.
 * The low bit of every shifted value is zero, so the copy begins at index zero. */
static inline u32 copy_start_index(u32 buffer, u32 limit, u32 count,
                                   u32 first_vertex, u32 vertex_count, const RibbonVertex *dst)
{
    return (((buffer << 1) | (limit << 1) | (count << 1) |
             (first_vertex << 1) | (vertex_count << 1) | ((u32)dst << 1)) & 1U);
}

void func_000ff894(Ribbon *ribbon, s32 buffer)
{
    RibbonTipSizes sizes;
    u32 style;
    s32 limit;
    s32 visible_vertices;
    s32 first_vertex, vertex_count, index;
    s32 count;
    float left_x, left_y, right_x, right_y, direction, direction_x;
    float center_x, center_y;
    RibbonVertex *dst, *src;
    s32 x, final_y;

    limit = ribbon->pairs * 2 - 2;
    style = ribbon->style - 1;
    sizes = D_801B4C78;
    visible_vertices = ribbon->visible * 2;
    center_x = 0.0f;
    center_y = 0.0f;
    if (ribbon->selected != -1)
        limit = ribbon->point_index[ribbon->selected] * 2 - 2;
    else if (ribbon->percent != -1)
        limit = limit * ribbon->percent / 100;
    if (visible_vertices + sizes.count[(u8)style] * 2 < limit) {
        count = ribbon->step;
        ribbon->visible += count;
    } else {
        ribbon->growing = 0;
    }

    count = visible_vertices;
    if (count - 20 < 0) {
        first_vertex = 0;
        vertex_count = count;
    } else {
        first_vertex = count - 20;
        vertex_count = 20;
    }
    src = ribbon->base + first_vertex;
    dst = ribbon->vertices[buffer] + first_vertex;
    for (index = copy_start_index(buffer, limit, count, first_vertex, vertex_count, dst); index < vertex_count; index++, dst++, src++) {
        dst->x = src->x;
        dst->y = src->y;
    }
    dst -= 2;
    left_x = src->x;
    left_y = src->y;
    src++;
    right_x = src->x;
    right_y = src->y;
    dst->x = left_x;
    dst->y = left_y;
    dst++;
    dst->x = right_x;
    dst->y = right_y;
    dst++;

    direction = func_0002d3e0(left_y - right_y, left_x - right_x) + D_801B4C88;
    {
        double step = D_801B4C90;
        direction_x = func_00020bf0(direction) * step;
        direction = sinf(direction) * step;
    }
    for (index = 0; index < sizes.count[(u8)style]; index++) {
        float left, top, right, bottom, scale;
        float shift_x, shift_y;
        s32 next_pair;
        next_pair = index + 1;
        shift_x = direction_x * index;
        left = left_x + shift_x;
        right = right_x + shift_x;
        center_x = (left + right) / 2.0f;
        shift_y = direction * index;
        top = left_y + shift_y;
        bottom = right_y + shift_y;
        center_y = (top + bottom) / 2.0f;
        scale = sizes.count[(u8)style] - 1;
        scale = (2.0f / scale) * (sizes.count[(u8)style] - next_pair);
        if (index != (sizes.count[(u8)style] - 1)) {
            left = (left - center_x) * scale + center_x;
            top = (top - center_y) * scale + center_y;
            right = (right - center_x) * scale + center_x;
            bottom = (bottom - center_y) * scale + center_y;
        } else {
            left = center_x;
            right = center_x;
            top = center_y;
            bottom = center_y;
        }
        dst->x = func_00011170(left);
        dst->y = func_00011170(top);
        dst++;
        dst->x = func_00011170(right);
        dst->y = func_00011170(bottom);
        dst++;
    }
    x = (s32)center_x;
    final_y = (s32)center_y;
    limit = ribbon->vertex_bytes;
    first_vertex = (u32)limit / sizeof(RibbonVertex);
    src = ribbon->vertices[buffer] + first_vertex;
fill_remaining:
    if (dst < src) {
        dst->x = x;
        dst->y = final_y;
        dst++;
        goto fill_remaining;
    }
}
