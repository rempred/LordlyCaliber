/*
 * Turn sampled cutscene paths into paired ribbon vertices.
 * Build two draw buffers, update the tip and vertex colors, and emit
 * the ribbon as batches of connected quads.
 */
#include "common/bcopy.h"
#include "game/boot_euler_matrix.h"
#include "game/boot_memory_copy.h"
#include "game/dispatch_color.h"
#include "game/dispatch_path.h"
#include "game/dispatch_ribbon.h"
#include "game/resource_arena.h"

typedef float f32;

typedef struct {
    u8 pad[0x10];
    s32 idx[1];
} Match2B6;

extern const double D_80243D40;
extern const double D_80243D48;
extern const double D_80243D50;
extern DispatchColor D_80243D58;
extern DispatchColor D_80243D68;
extern const double D_80243D88;
extern const double D_80243D90;
extern RibbonTipSizes D_80243D78;
extern const double D_80243D98;
extern u8 D_80243BC0[];

extern float __builtin_sqrtf(float value);
void *resource_alloc(u32 bytes);
void *resource_free(void *pointer);
float func_0002d3e0(float y, float x);
void func_002A1EC4(float *out_x, float *out_y, s16 samples, s16 count, float *x, float *y);
void guScale(void *matrix, float x, float y, float z);
void func_00019e10(void);

s16 func_002B6F40(float x, float y, float *point_x, float *point_y, s16 count)
{
    float dx = x - point_x[0];
    float dy = y - point_y[0];
    float nearest_distance = dx * dx + dy * dy;
    s16 nearest = 0;
    s16 index;

    for (index = 1; index < count; index++) {
        float distance;
        dx = x - point_x[index];
        dy = y - point_y[index];
        distance = dx * dx + dy * dy;
        if (distance < nearest_distance) {
            nearest_distance = distance;
            nearest = index;
        }
    }
    return nearest;
}

float func_002B6FE4(float *point_x, float *point_y, s32 count)
{
    s32 index;
    float length = 0.0f;
    for (index = 0; index < count - 1; index++) {
        float dx;
        float dy;
        dx = point_x[index + 1] - point_x[index];
        dy = point_y[index + 1] - point_y[index];
        dx = dx * dx + dy * dy;
        length += __builtin_sqrtf(dx);
    }
    return length;
}

static __inline__ void set_vertex(RibbonVertex *vertex, s16 x, s16 y, s32 style)
{
    bzero(vertex, sizeof(*vertex));
    vertex->x = x;
    vertex->y = y;
    switch (style) {
    case 0:
        vertex->color[0] = 100; vertex->color[1] = 120; vertex->color[2] = 250;
        break;
    case 1:
        vertex->color[0] = 255; vertex->color[1] = 50; vertex->color[2] = 50;
        break;
    case 2:
        vertex->color[0] = 50; vertex->color[1] = 255; vertex->color[2] = 100;
        break;
    case 3:
        vertex->color[0] = 200; vertex->color[1] = 100; vertex->color[2] = 180;
        break;
    }
    vertex->color[3] = 112;
}

void func_002B7098(float **edges, s32 count, RibbonVertex *cursor, s32 style)
{
    RibbonVertex *next = cursor;
    s32 index;
    for (index = 0; index < count; index++) {
        s32 x0 = func_00011170(2.0f * edges[0][index]);
        s32 y0 = func_00011170(2.0f * edges[1][index]);
        s32 x1 = func_00011170(2.0f * edges[2][index]);
        s32 y1 = func_00011170(2.0f * edges[3][index]);
        set_vertex(next++, x0, -y0, style);
        set_vertex(next++, x1, -y1, style);
    }
}

static inline s16 Nearest2B6(f32 x, f32 y, f32 *ax, f32 *ay, s16 n) {
    f32 dx = x - ax[0];
    f32 dy = y - ay[0];
    f32 best = dx * dx + dy * dy;
    s16 k = 0;
    s16 j;
    for (j = 1; j < n; j++) {
        f32 d;
        dx = x - ax[j];
        dy = y - ay[j];
        d = dx * dx + dy * dy;
        if (d < best) {
            best = d;
            k = j;
        }
    }
    return k;
}

void func_002B730C(Match2B6 *matches, f32 *source_x, f32 *source_y, s32 source_count, s32 count, f32 *point_x, f32 *point_y) {
    s32 i;
    matches->idx[0] = 0;
    matches->idx[count - 1] = source_count - 1;
    for (i = 1; i < count - 1; i++) {
        matches->idx[i] = Nearest2B6(point_x[i], point_y[i], source_x, source_y, source_count);
    }
}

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

void func_002B7424(float *x, float *y, s32 count, DispatchRibbon *ribbon, s32 width, u8 allocate)
{
    float *edge[4];
    RibbonVertex *vertex_buffer;
    float *samples_x, *samples_y;
    s32 half;
    s32 extent, segment, vertex_pairs, control;
    float distance = 0.0f, dx, dy, angle;
    float offset[2];
    /* The retail frame reserves eight bytes after the two offset components. */
    u8 frame_padding[8];

    double angle_scale;
    s32 sample_count;
    s32 pair_count;
    s32 search_count;

    samples_x = resource_alloc_tree_scan(400 * sizeof(float));
    samples_y = resource_alloc_tree_scan(400 * sizeof(float));
    func_002A1EC4(samples_x, samples_y, 400, count, x, y);
    for (segment = 0; segment < 399; segment++) {
        dx = samples_x[segment + 1] - samples_x[segment];
        dy = samples_y[segment + 1] - samples_y[segment];
        dx = dx * dx + dy * dy;
        distance += __builtin_sqrtf(dx);
    }
    half = (s32)distance / 2;
    ribbon->length = distance;
    edge[0] = resource_alloc_tree_scan(half * 8 * sizeof(float));
    for (extent = 1; extent < 4; extent++)
        edge[extent] = edge[0] + extent * half * 2;
    resource_free(samples_x);
    resource_free(samples_y);
    samples_x = resource_alloc_tree_scan(half * 2 * sizeof(float));
    samples_y = resource_alloc_tree_scan(half * 2 * sizeof(float));
    pair_count = half * 2;
    func_002A1EC4(samples_x, samples_y, half * 2, count, x, y);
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
    angle_scale = D_80243D40;
    angle = func_0002d3e0(samples_x[2] - samples_x[0], samples_y[2] - samples_y[0]) * angle_scale / D_80243D48;
    ribbon->first_angle = angle;
    angle = func_0002d3e0(samples_x[sample_count - 1] - samples_x[sample_count - 2],
                          samples_y[sample_count - 1] - samples_y[sample_count - 2]) * angle_scale / D_80243D48;
    ribbon->last_angle = angle;
    for (extent = 0; extent < sample_count; extent++) {
        if (extent != sample_count - 1)
            angle = func_0002d3e0(samples_y[extent + 1] - samples_y[extent], samples_x[extent + 1] - samples_x[extent]);
        angle += D_80243D50;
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
    func_002B7098(edge, vertex_pairs, vertex_buffer, ribbon->color_style);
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

#define INDEX(v) ((u32)((v) * 2) & 0xFF)
#define TRIANGLE(a, b, c) ((INDEX(a) << 16) | (INDEX(b) << 8) | INDEX(c))
#define EMIT_QUAD() { \
    CombatDrawCommand *command = cursor++; \
    command->first = 0x06000000 | TRIANGLE(vertex, vertex + 2, vertex + 3); \
    command->second = TRIANGLE(vertex, vertex + 3, vertex + 1); \
}
#define LOAD_VERTICES(n) { \
    CombatDrawCommand *command = cursor++; \
    command->first = 0x01000000 | (((u32)(n) & 0xFF) << 12) | (((u32)(n) & 127) << 1); \
    command->second = (u32)vertices; \
}

void func_002B7950(DispatchRibbon *ribbon, CombatDrawCommand **display_list, s32 buffer)
{
    RibbonVertex *vertices = ribbon->vertices[buffer];
    CombatDrawCommand *cursor = *display_list;
    s32 batch, vertex, strip_vertices;

    for (batch = 0; batch < ribbon->pairs / 14; batch++) {
        LOAD_VERTICES(30);
        for (vertex = 0; vertex < 28; vertex += 2)
            EMIT_QUAD();
        vertices += 28;
    }
    batch = ribbon->pairs % 14;
    strip_vertices = batch * 2;
    batch = strip_vertices + 2;
    LOAD_VERTICES(batch);
    for (vertex = 0; vertex < batch - 2; vertex += 2)
        EMIT_QUAD();
    *display_list = cursor;
}

#undef INDEX
#undef TRIANGLE
#undef EMIT_QUAD
#undef LOAD_VERTICES

s32 func_002B7B40(s32 start, s32 vertex_address, u8 *record, DispatchColor *first,
                  DispatchColor *second, s32 width)
{
    s32 vertex_count = ((DispatchRibbon *)record)->pairs * 2;
    s32 pair_vertex, offset, channel, index;
    RibbonVertex *vertex = (RibbonVertex *)vertex_address - 20;

    for (offset = -10; offset < width; offset++) {
        index = start + offset * 2;
        if ((index < vertex_count) & (index >= 0)) {
            index = offset;
            if (index < 0) index = 0;
            for (pair_vertex = 0; pair_vertex < 2; pair_vertex++, vertex++) {
                channel = 0;
                do {
                    s32 value;
                    value = first->channels[channel] - second->channels[channel];
                    if (value != 0) {
                        value = (value / width) * (width - index);
                        value += second->channels[channel];
                        if (value > 255) {
                            value = 255;
                        }
                        if (value < 0) {
                            value = 0;
                        }
                        vertex->color[channel] = value;
                    }
                } while (++channel < 4);
            }
        } else {
            vertex += 2;
        }
    }
    for (offset = width; offset < width + 4; offset++) {
        index = start + offset * 2;
        if ((index < vertex_count) & (index >= 0)) {
            index = offset - width;
            for (pair_vertex = 0; pair_vertex < 2; pair_vertex++, vertex++) {
                for (channel = 0; channel < 4; channel++) {
                    s32 value;
                    value = first->channels[channel] - second->channels[channel];
                    value = (value / 4) * index;
                    value += second->channels[channel];
                    if (value > 255) {
                        value = 255;
                    }
                    if (value < 0) {
                        value = 0;
                    }
                    vertex->color[channel] = value;
                }
            }
        } else {
            vertex += 2;
        }
    }
    return 0;
}

void func_002B7D28(u8 *record)
{
    DispatchRibbon *ribbon = (DispatchRibbon *)record;
    u16 *phase = (u16 *)&ribbon->fields78[0x80 - 0x78];
    u16 next = *phase + 2;
    s32 wrap;

    *phase = next;
    wrap = (s16)next > 0x40;
    if (wrap) {
        *phase = 0;
    }
}

static void func_002B7D50(DispatchRibbon *ribbon, s32 buffer)
{
    DispatchColor first = D_80243D58;
    DispatchColor second = D_80243D68;
    s32 width = 0x20;
    s32 base;
    s32 x;
    switch (ribbon->color_style) {
        case 0:
            break;
        case 1:
            first.channels[0] = 0xFF;
            first.channels[1] = 0x32;
            first.channels[2] = 0x32;
            second.channels[0] = 0xFF;
            second.channels[1] = 0x32;
            second.channels[2] = 0x32;
            break;
        case 2:
            first.channels[0] = 0x32;
            first.channels[1] = 0xFF;
            first.channels[2] = 0x64;
            second.channels[0] = 0x32;
            second.channels[1] = 0xFF;
            second.channels[2] = 0x64;
            break;
        case 3:
            first.channels[0] = 0xC8;
            first.channels[1] = 0x64;
            first.channels[2] = 0xB4;
            second.channels[0] = 0xC8;
            second.channels[1] = 0x64;
            second.channels[2] = 0xB4;
            break;
    }
    base = *(s16 *)&ribbon->fields78[0x80 - 0x78];
    base *= 2;
    for (x = -0x82; x < (ribbon->pairs + width) * 2; x += 0x82) {
        func_002B7B40(base + x, (s32)ribbon->vertices[buffer] + (base + x) * sizeof(RibbonVertex),
                      (u8 *)ribbon, &first, &second, width);
    }
}

static inline u32 align_down(u32 bytes, unsigned shift)
{
    bytes >>= shift;
    bytes <<= shift;
    return bytes;
}

void func_002B7EDC(DispatchRibbon *ribbon, s32 buffer)
{
    RibbonTipSizes sizes;
    u32 style;
    s32 visible_vertices;
    s32 index;
    u32 vertex_index;
    float left_x, left_y, right_x, right_y, direction, direction_x;
    float center_x, center_y;
    RibbonVertex *dst, *src;
    s32 final_x, final_y;
    u8 *alpha;
    u32 limit;

    style = ribbon->tip_style - 1;
    sizes = D_80243D78;
    visible_vertices = ribbon->visible * 2;
    center_x = 0.0f;
    center_y = 0.0f;
    vertex_index = buffer;
    dst = ribbon->vertices[vertex_index];
    src = ribbon->base;
    for (index = 0; index < visible_vertices; index++, dst++, src++) {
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

    direction = func_0002d3e0(left_y - right_y, left_x - right_x) + D_80243D88;
    {
        double step = D_80243D90;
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
    final_x = (s32)center_x;
    final_y = (s32)center_y;

    /* Stage the 16-byte alignment so KMC keeps the 184-byte frame and both
     * spill offsets. The four stages fold into the vertex count shift. */
    limit = align_down(ribbon->vertex_bytes, 1);
    limit = align_down(limit, 2);
    limit = align_down(limit, 3);
    limit = align_down(limit, 4);
    vertex_index = limit / sizeof(RibbonVertex);
    src = ribbon->vertices[buffer] + vertex_index;
    alpha = (u8 *)dst + (sizeof(RibbonVertex) - 1);
fill_remaining:
    if (dst < src) {
        dst->x = final_x;
        ((RibbonVertex *)(alpha - (sizeof(RibbonVertex) - 1)))->y = final_y;
        *alpha = 0;
        alpha += sizeof(RibbonVertex);
        dst++;
        goto fill_remaining;
    }
}

void func_002B8290(u8 *record, s32 buffer)
{
    DispatchRibbon *ribbon = (DispatchRibbon *)record;
    RibbonVertex *src = ribbon->base;
    s32 count = ribbon->visible;
    RibbonVertex *vertex = ribbon->vertices[buffer];
    RibbonVertex *end = vertex + count;

    if (ribbon->shade) {
        for (;;) {
            u8 alpha;
            if (vertex >= end) break;
            alpha = src->color[3];
            src += 2;
            (vertex++)->color[3] = alpha;
            (vertex++)->color[3] = alpha;
        }
    }
}

void func_002B82E4(DispatchRibbon *ribbon, s32 buffer)
{
    RibbonVertex *vertex, *end;
    s32 count, index;
    count = ribbon->visible;
    vertex = ribbon->vertices[buffer];
    end = vertex + count;
    index = 0;
    if (ribbon->shade) {
        for (;;) {
            s32 alpha;
            if (vertex >= end) break;
            alpha = vertex->color[3];
            alpha *= index;
            alpha /= count;
            if (alpha < 0) alpha = 0;
            if (alpha > 255) alpha = 255;
            (vertex++)->color[3] = alpha;
            (vertex++)->color[3] = alpha;
            index += 2;
        }
    }
}

#define EMIT(word0, word1) {       \
    CombatDrawCommand *command = cursor++;  \
    command->first = (word0);          \
    command->second = (u32)(word1);    \
}

void func_002B8394(DispatchRibbon *ribbon, CombatDrawCommand **list, RibbonMatrix **matrices, s32 buffer, float scale_x, float scale_y)
{
    CombatDrawCommand *cursor = *list;
    RibbonMatrix *matrix = *matrices;
    {
        RibbonVertex *base = ribbon->base;
        RibbonVertex *vertex = ribbon->vertices[buffer];
        RibbonVertex *end = vertex + ribbon->visible;
        if (ribbon->shade) {
            for (;;) {
                if (vertex < end) {
                    u8 alpha = base->color[3];
                    (vertex++)->color[3] = alpha;
                    (vertex++)->color[3] = alpha;
                    base += 2;
                } else {
                    break;
                }
            }
        }
    }
    func_002B7D50(ribbon, buffer);
    func_002B7EDC(ribbon, buffer);
    {
        RibbonVertex *vertex, *end;
        s32 count, index;
        count = ribbon->visible;
        vertex = ribbon->vertices[buffer];
        end = vertex + count;
        index = 0;
        if (ribbon->shade) {
            for (;;) {
                s32 alpha;
                if (vertex >= end) break;
                alpha = vertex->color[3];
                alpha *= index;
                alpha /= count;
                if (alpha < 0) alpha = 0;
                if (alpha > 255) alpha = 255;
                (vertex++)->color[3] = alpha;
                (vertex++)->color[3] = alpha;
                index += 2;
            }
        }
    }
    guScale(matrix, scale_x * D_80243D98, scale_y * D_80243D98, 0.5f);
    EMIT(0xDA380000, matrix++);
    EMIT(0xDE000000, D_80243BC0);
    func_002B7950(ribbon, &cursor, buffer);
    EMIT(0xD8380002, 0x40);
    *list = cursor;
    *matrices = matrix;
}

#undef EMIT

void func_002B85B8(void **o) {
    func_00019e10();
    resource_free(o[0]);
    resource_free(o[1]);
    resource_free(o[2]);
    resource_free(o);
}

void func_002B8600(u8 *record, s32 percent)
{
    DispatchRibbon *ribbon = (DispatchRibbon *)record;

    ribbon->percent = percent;
}
