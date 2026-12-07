#include "game/ovl06_ribbon.h"

extern const double D_801B4C60, D_801B4C68, D_801B4C70;
extern float __builtin_sqrtf(float x);
void *resource_alloc(u32 bytes);
void *resource_free(void *pointer);
void memset_00023780(void *dest, s32 bytes);
void memcpy_aligned(void *dest, void *src, s32 bytes);
float func_0002d3e0(float y, float x);
float func_00020bf0(float angle);
float sinf(float angle);
s32 func_00011170(float coordinate);
void func_000fed00(float *out_x, float *out_y, s16 samples, s16 count, float *x, float *y);

static inline s16 nearest_sample(float control_x, float control_y, float *samples_x, float *samples_y, s16 limit)
{
    float dx, dy;
    s16 nearest = 0, j;
    float best;
    dx = control_x - samples_x[0];
    dy = control_y - samples_y[0];
    best = dx * dx + dy * dy;
    for (j = 1; j < limit; j++) {
        float squared;
        dx = control_x - samples_x[j];
        dy = control_y - samples_y[j];
        squared = dx * dx + dy * dy;
        if (squared < best) {
            best = squared;
            nearest = j;
        }
    }
    return nearest;
}

void func_000ff018(float *x, float *y, s32 count, Ribbon *ribbon, s32 width, u8 allocate)
{
    float *edge[4];
    RibbonVertex *vertex_buffer;
    float *samples_x, *samples_y;
    s32 half;
    RibbonVertex *vertex;
    float **edges;
    s32 pair, extent, segment, vertex_pairs, control;
    float distance = 0.0f, dx, dy, angle;
    float offset[2];
    /* The retail frame reserves eight bytes after the two offset components. */
    u8 frame_padding[8];

    double angle_scale;
    s32 sample_count;
    s32 pair_count;
    s32 search_count;

    samples_x = resource_alloc(400 * sizeof(float));
    samples_y = resource_alloc(400 * sizeof(float));
    func_000fed00(samples_x, samples_y, 400, count, x, y);
    for (segment = 0; segment < 399; segment++) {
        dx = samples_x[segment + 1] - samples_x[segment];
        dy = samples_y[segment + 1] - samples_y[segment];
        dx = dx * dx + dy * dy;
        distance += __builtin_sqrtf(dx);
    }
    half = (s32)distance / 2;
    ribbon->length = distance;
    edge[0] = resource_alloc(half * 8 * sizeof(float));
    for (extent = 1; extent < 4; extent++)
        edge[extent] = edge[0] + extent * half * 2;
    resource_free(samples_x);
    resource_free(samples_y);
    samples_x = resource_alloc(half * 2 * sizeof(float));
    samples_y = resource_alloc(half * 2 * sizeof(float));
    pair_count = half * 2;
    func_000fed00(samples_x, samples_y, half * 2, count, x, y);
    if (!allocate) {
        ribbon->point_index[0] = 0;
        ribbon->point_index[count - 1] = pair_count - 1;
        search_count = pair_count;
        for (control = 1; control < count - 1; control++) {
            ribbon->point_index[control] = nearest_sample(x[control], y[control], samples_x, samples_y, search_count);
        }
    }
    sample_count = half * 2;
    ribbon->middle_x = samples_x[half];
    /* Both retail stores read the midpoint from the x samples. */
    ribbon->middle_y = samples_x[half];
    angle_scale = D_801B4C60;
    angle = func_0002d3e0(samples_x[2] - samples_x[0], samples_y[2] - samples_y[0]) * angle_scale / D_801B4C68;
    ribbon->first_angle = angle;
    angle = func_0002d3e0(samples_x[sample_count - 1] - samples_x[sample_count - 2],
                          samples_y[sample_count - 1] - samples_y[sample_count - 2]) * angle_scale / D_801B4C68;
    ribbon->last_angle = angle;
    for (extent = 0; extent < sample_count; extent++) {
        if (extent != sample_count - 1)
            angle = func_0002d3e0(samples_y[extent + 1] - samples_y[extent], samples_x[extent + 1] - samples_x[extent]);
        angle += D_801B4C70;
        offset[0] = func_00020bf0(angle) * width;
        offset[1] = sinf(angle) * width;
        edge[0][extent] = offset[0] + samples_x[extent];
        edge[1][extent] = offset[1] + samples_y[extent];
        edge[2][extent] = -offset[0] + samples_x[extent];
        edge[3][extent] = -offset[1] + samples_y[extent];
    }
    vertex_pairs = half * 2;
    extent = half * 4 * sizeof(RibbonVertex);
    vertex_buffer = resource_alloc(extent);
    vertex = vertex_buffer;
    edges = edge;
    for (pair = 0; pair < vertex_pairs; pair++) {
        s16 rounded_right_y, right_y;
        s16 left_x = func_00011170(2.0f * edges[0][pair]);
        s16 left_y = func_00011170(2.0f * edges[1][pair]);
        s16 right_x = func_00011170(2.0f * edges[2][pair]);
        rounded_right_y = func_00011170(2.0f * edges[3][pair]);
        left_y = -left_y;
        {
            RibbonVertex *point = vertex++;
            memset_00023780(point, sizeof(*point));
            right_y = -rounded_right_y;
            point->x = left_x;
            point->y = left_y;
            point->color[0] = 0;
            point->color[1] = 0;
            point->color[2] = 0;
            point->color[3] = 255;
        }
        {
            RibbonVertex *point = vertex++;
            memset_00023780(point, sizeof(*point));
            point->x = right_x;
            point->y = right_y;
            point->color[0] = 0;
            point->color[1] = 0;
            point->color[2] = 0;
            point->color[3] = 255;
        }
    }
    resource_free(edge[0]);
    ribbon->vertices[0] = vertex_buffer;
    vertex_buffer = resource_alloc(extent);
    memcpy_aligned(vertex_buffer, ribbon->vertices[0], extent);
    ribbon->vertices[1] = vertex_buffer;
    vertex_buffer = resource_alloc(extent);
    memcpy_aligned(vertex_buffer, ribbon->vertices[0], extent);
    ribbon->base = vertex_buffer;
    ribbon->pairs = half * 2 - 2;
    ribbon->vertex_bytes = extent;
    resource_free(samples_x);
    resource_free(samples_y);
}
