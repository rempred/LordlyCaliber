/*
 * Compose the prologue cursor, ribbons, images, sprites and sparks.
 * Sample splines into pairs of RibbonVertex records and draw the
 * visible segments and tips using alternating buffers.
 */
#include "common/bcopy.h"
#include "common/types.h"
#include "game/boot_display_frame_buffers.h"
#include "game/boot_memory_copy.h"
#include "game/combat_draw_commands.h"
#include "game/ovl06_ribbon.h"
#include "game/ovl06_texture.h"
#include "game/ovl06_scene_calls.h"

typedef float f32;

typedef struct {
    u16 state;
    u8 unk02[2];
    f32 x;
    f32 y;
    u8 unk0C;
    u8 alpha;
    u8 unk0E[8];
    s16 timer;
    u16 frame;
} SparkFA5;

typedef struct {
    s16 image, duration, x, offset;
} SparkFrame;

typedef struct {
    s16 h0;
    u8 unk02[2];
    s32 w4;
    u8 unk08[4];
    s32 wC;
    u8 unk10[0x74];
    s32 x84;
    u8 x88;
    u8 x89;
    u8 x8A;
    u8 x8B;
} Widget3390;

typedef RibbonGfx Gfx;

typedef struct {
    u16 state;
    u8 unk02[6];
    f32 x;
    f32 y;
    f32 z;
    f32 scale;
    s16 alpha;
} CursorFA5;

typedef struct {
    u16 state;
    u8 unk02[0x16];
    s16 t;
    s16 n;
    s16 cur[4];
    s16 from[4];
    s16 to[4];
    u8 unk34[4];
    void *bufA;
    void *bufB;
} TweenFA5;

typedef struct {
    u16 state;
    u8 unk02[2];
    f32 x;
    f32 y;
    void *model;
    s16 alpha;
} SpriteFA5;

typedef struct {
    u8 field_000[0x194];
    s32 field_194, buffer;
    u8 field_19C[0x34];
    void *images[5];
    CursorFA5 cursor;
    u8 field_200[0x58];
    struct {
        TweenFA5 tween;
        s32 counter;
        u8 field_44[8];
    } tweens[5];
    u8 sprites[4][0x1C];
    u8 field_444[4][0x1C];
    SparkFA5 sparks[4];
    Ribbon *ribbons[3];
} WidgetScene;

typedef RibbonMatrix MtxFA5;

typedef double f64;

extern u16 gCardMatrixCount;
extern u8 *const D_801B3E20;
#define WIDGET_SCENE ((WidgetScene *)D_801B3E20)
extern const SparkFrame D_801B4994[];
extern Gfx *gTitleCardDisplayListCursor;

#define TITLE_COMMAND(a, b) { \
    Gfx *command = gTitleCardDisplayListCursor++; \
    command->w0 = (a); \
    command->w1 = (b); \
}

extern const CombatDrawCommand D_801869C8[];
extern const CombatDrawCommand D_801B4828[];
extern f64 D_801B4CA0[];
extern f64 D_801B4CF8[];
extern const double D_801B4C58;
extern const double D_801B4C60;
extern const double D_801B4C68;
extern const double D_801B4C70;
extern const double D_801B4C88;
extern const double D_801B4C90;
extern const CombatDrawCommand D_801B49D0[];

void guMtxF2L(f32 matrix[4][4], void *packed);
void guTranslateF(f32 matrix[4][4], f32 x, f32 y, f32 z);
void func_000FDFA0(void *record);
void func_000fd300(CursorFA5 *o);
void func_000FD9F8(TweenFA5 *tw);
void func_000FDD24(SpriteFA5 *o);
void func_000225d0(void *m, f32 l, f32 r, f32 b, f32 t, f32 n, f32 f, f32 scale);
extern f32 __builtin_sqrtf(f32 value);
void *resource_alloc(u32 bytes);
void *resource_free(void *pointer);
float func_0002d3e0(float y, float x);
float func_00020bf0(float angle);
float sinf(float angle);
s32 func_00011170(float coordinate);
void guScale(void *matrix, float x, float y, float z);
void func_000fd23c(void *data);

static void func_000FE370(SparkFA5 *sprite)
{
    f32 matrix[4][4];
    void *image;

    if (!sprite->state)
        return;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x4041C8);
    COMBAT_DRAW_PAIR(0xFCFF97FF, 0xFF2CFE7F);
    COMBAT_DRAW_PAIR(0xFA000000, sprite->alpha);
    if (--sprite->timer == 0) {
        if (++sprite->frame >= 7)
            sprite->frame = 0;
        sprite->timer = D_801B4994[(s16)sprite->frame].duration;
    }
    guTranslateF(matrix, sprite->x + D_801B4994[(s16)sprite->frame].offset, sprite->y, 0.0f);
    guMtxF2L(matrix, g_active_frame_buffers->matrix_slots[gCardMatrixCount].matrix);
    COMBAT_DRAW_PAIR(0xDA380000, (u32)g_active_frame_buffers->matrix_slots[gCardMatrixCount].matrix);
    gCardMatrixCount++;
    switch (D_801B4994[(s16)sprite->frame].image) {
    case 0: image = WIDGET_SCENE->images[0]; break;
    case 1: image = WIDGET_SCENE->images[1]; break;
    case 2: image = WIDGET_SCENE->images[2]; break;
    case 3: image = WIDGET_SCENE->images[3]; break;
    case 4: image = WIDGET_SCENE->images[4]; break;
    default: for (;;) {}
    }
    func_000fcd70(image, D_801B4994[(s16)sprite->frame].x, 0);
    COMBAT_DRAW_PAIR(0xD8380002, 0x40);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

void func_000FE5FC(Widget3390 *w)
{
    WidgetScene *scene = (WidgetScene *)w;
    MtxFA5 *mp;
    u32 k;
    u32 i;
    if (scene->field_194 == 0) {
        return;
    }
    TITLE_COMMAND(0xDE000000, ((u32)D_801869C8));
    TITLE_COMMAND(0xE7000000, 0x00000000);
    TITLE_COMMAND(0xED000048, 0x004FC308);
    TITLE_COMMAND(0xE7000000, 0x00000000);
    TITLE_COMMAND(0xE7000000, 0x00000000);
    func_000225d0(g_active_frame_buffers->matrix_slots[gCardMatrixCount].matrix, -160.0f, 160.0f, -120.0f, 120.0f, -1000.0f, 1000.0f, 1.0f);
    {
        Gfx *_g = gTitleCardDisplayListCursor++;
        _g->w0 = 0xDA380007;
        _g->w1 = (u32)g_active_frame_buffers->matrix_slots[gCardMatrixCount].matrix;
        gCardMatrixCount++;
    }
    TITLE_COMMAND(0xDE000000, ((u32)D_801B4828));
    func_000fd300(&scene->cursor);
    mp = (MtxFA5 *)g_active_frame_buffers->matrix_slots[gCardMatrixCount].matrix;
    for (k = 0; k < 3; k++) {
        if (scene->ribbons[k] != 0) {
            func_000ffdfc(scene->ribbons[k], &gTitleCardDisplayListCursor, &mp, scene->buffer);
        }
    }
    scene->buffer ^= 1;
    gCardMatrixCount += mp - (MtxFA5 *)g_active_frame_buffers->matrix_slots[gCardMatrixCount].matrix;
    TITLE_COMMAND(0xDE000000, ((u32)D_801B4828));
    for (i = 0; i < 5; i++) {
        func_000FD9F8(&scene->tweens[i].tween);
    }
    for (i = 0; i < 4; i++) {
        func_000FDD24((SpriteFA5 *)scene->sprites[i]);
    }
    for (i = 0; i < 4; i++) {
        func_000FDFA0(scene->field_444[i]);
    }
    for (i = 0; i < 4; i++) {
        func_000FE370(&scene->sparks[i]);
    }
    TITLE_COMMAND(0xE7000000, 0x00000000);
}

static void func_000FE8EC(f32 *x, f32 *y, f32 *z, s16 n)
{
    s32 i;
    f64 t;
    z[0] = 0.0f;
    z[n - 1] = 0.0f;
    for (i = 0; i < n - 1; i++) {
        D_801B4CA0[i] = x[i + 1] - x[i];
        D_801B4CF8[(i + 1) - 1] = (y[i + 1] - y[i]) / D_801B4CA0[i];
    }
    z[1] = D_801B4CF8[(2) - 1] - D_801B4CF8[(1) - 1] - D_801B4CA0[0] * z[0];
    D_801B4CF8[(1) - 1] = 2.0f * (x[2] - x[0]);
    for (i = 1; i < n - 2; i++) {
        t = D_801B4CA0[i] / D_801B4CF8[(i) - 1];
        z[i + 1] = D_801B4CF8[(i + 2) - 1] - D_801B4CF8[(i + 1) - 1] - z[i] * t;
        D_801B4CF8[(i + 1) - 1] = 2.0f * (x[i + 2] - x[i]) - D_801B4CA0[i] * t;
    }
    z[n - 2] -= D_801B4CA0[n - 2] * z[n - 1];
    for (i = n - 2; i > 0; i--) {
        z[i] = (z[i] - D_801B4CA0[i] * z[i + 1]) / D_801B4CF8[(i) - 1];
    }
}

static inline f32 SplineFA5(f32 x, f32 *t, f32 *y, f32 *m, s16 n)
{
    s32 lo = 0;
    s32 hi = n - 1;
    s32 mid;
    f32 d;
    f32 h;
    while (lo < hi) {
        mid = (lo + hi) / 2;
        if (t[mid] < x) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    lo -= lo > 0;
    d = x - t[lo];
    h = t[lo + 1] - t[lo];
    return ((((m[lo + 1] - m[lo]) * d) / h + m[lo] * 3.0f) * d +
            ((y[lo + 1] - y[lo]) / h - (2.0f * m[lo] + m[lo + 1]) * h)) * d + y[lo];
}

static void func_000feb30(f32 x, f32 *outA, f32 *outB, f32 *t, f32 *yA, f32 *yB, f32 *mA, f32 *mB, s16 n)
{
    *outA = SplineFA5(x, t, yA, mA, n);
    *outB = SplineFA5(x, t, yB, mB, n);
}

static void func_000fed00(f32 *out_x, f32 *out_y, s16 samples, s16 count, f32 *x, f32 *y)
{
    s16 sample;
    s32 i;
    f32 *distance, *coeff_x, *coeff_y;

    if (count == 2) {
        f32 step_x = (x[1] - x[0]) / samples;
        f32 step_y = (y[1] - y[0]) / samples;
        out_x[0] = x[0];
        out_y[0] = y[0];
        for (sample = 1; sample < samples; sample++) {
            out_x[sample] = out_x[sample - 1] + step_x;
            out_y[sample] = out_y[sample - 1] + step_y;
        }
    } else {
        distance = resource_alloc(count * sizeof(f32));
        coeff_x = resource_alloc(count * sizeof(f32));
        coeff_y = resource_alloc(count * sizeof(f32));
        distance[0] = 0.0f;
        for (i = 1; i < count; i++) {
            f32 dx = x[i] - x[i-1];
            f32 dy = y[i] - y[i-1];
            distance[i] = distance[i-1] + __builtin_sqrtf(dx * dx + dy * dy);
        }
        for (i = 1; i < count; i++)
            distance[i] /= distance[count-1];
        func_000FE8EC(distance, x, coeff_x, count);
        func_000FE8EC(distance, y, coeff_y, count);
        for (sample = 0; sample < samples; sample++) {
            func_000feb30(D_801B4C58 / samples * sample, out_x, out_y, distance,
                          x, y, coeff_x, coeff_y, count);
            out_x++;
            out_y++;
        }
        resource_free(distance);
        resource_free(coeff_x);
        resource_free(coeff_y);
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
            bzero(point, sizeof(*point));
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
            bzero(point, sizeof(*point));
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

#define INDEX(v) ((u32)((v) * 2) & 0xFF)
#define TRIANGLE(a, b, c) ((INDEX(a) << 16) | (INDEX(b) << 8) | INDEX(c))
#define EMIT_QUAD() { \
    RibbonGfx *command = cursor++; \
    command->w0 = 0x06000000 | TRIANGLE(vertex, vertex + 2, vertex + 3); \
    command->w1 = TRIANGLE(vertex, vertex + 3, vertex + 1); \
}
#define LOAD_VERTICES(n) { \
    RibbonGfx *command = cursor++; \
    command->w0 = 0x01000000 | (((u32)(n) & 0xFF) << 12) | (((u32)(n) & 127) << 1); \
    command->w1 = (u32)vertices; \
}

void func_000ff6a4(Ribbon *ribbon, RibbonGfx **display_list, s32 buffer)
{
    RibbonVertex *vertices = ribbon->vertices[buffer];
    RibbonGfx *cursor = *display_list;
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

void func_000ffd00(u8 *record, s16 duration, u16 *start, u16 *end)
{
    Ribbon *ribbon = (Ribbon *)record;
    s32 i;
    for (i = 0; i < 4; i++) {
        ribbon->start_color[i] = *start++;
        ribbon->end_color[i] = *end++;
    }
    ribbon->elapsed = 0;
    ribbon->duration = duration;
}

void func_000ffd3c(u8 *record)
{
    Ribbon *ribbon = (Ribbon *)record;
    u32 i;
    if (ribbon->elapsed < ribbon->duration) {
        for (i = 0; i < 4; i++) {
            ribbon->color[i] = ribbon->start_color[i] +
                (ribbon->end_color[i] - ribbon->start_color[i]) * ribbon->elapsed / ribbon->duration;
        }
        ribbon->elapsed++;
    } else {
        for (i = 0; i < 4; i++) {
            ribbon->color[i] = ribbon->end_color[i];
        }
    }
}

#define EMIT(first, second) {       \
    RibbonGfx *command = cursor++;  \
    command->w0 = (first);          \
    command->w1 = (u32)(second);    \
}

void func_000ffdfc(Ribbon *ribbon, RibbonGfx **list, RibbonMatrix **matrices, s32 buffer)
{
    RibbonGfx *cursor = *list;
    RibbonMatrix *matrix = *matrices;
    {
        RibbonVertex *vertex = ribbon->vertices[buffer];
        RibbonVertex *base = ribbon->base;
        RibbonVertex *end = vertex + ribbon->visible;
        u8 channel;

        if (ribbon->shade) {
            for (;;) {
                if (vertex < end) {
                    for (channel = 0; channel < 4; channel++)
                        vertex->color[channel] = base->color[channel];
                    vertex += 2;
                    base += 2;
                } else {
                    break;
                }
            }
        }
    }
    func_000ff894(ribbon, buffer);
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
    guScale(matrix, 0.5f, 0.5f, 0.5f);
    EMIT(0xDA380000, matrix++);
    EMIT(0xDE000000, D_801B49D0);
    EMIT(0xFA000000, ((u32)(u8)ribbon->color[0] << 24) |
                     ((u32)(u8)ribbon->color[1] << 16) |
                     ((u32)(u8)ribbon->color[2] << 8) | (u8)ribbon->color[3]);
    func_000ff6a4(ribbon, &cursor, buffer);
    EMIT(0xD8380002, 0x40);
    *list = cursor;
    *matrices = matrix;
}

#undef EMIT

void func_00100038(void **p)
{
    resource_free(p[0]);
    resource_free(p[1]);
    resource_free(p[2]);
    resource_free(p);
}

void func_00100078(void *state, int value)
{
    *(int *)((unsigned char *)state + 0x50) = value;
}

Ribbon *func_00100080(float *x, float *y, s32 count, s32 percent, s32 style,
                      s32 start_extended, s32 shade, s16 step, s16 *color)
{
    Ribbon *ribbon = resource_alloc(sizeof(Ribbon));
    u32 channel;

    bzero(ribbon, sizeof(Ribbon));
    ribbon->first_x = x[0];
    ribbon->first_y = y[0];
    ribbon->last_x = x[count-1];
    ribbon->last_y = y[count-1];
    ribbon->style = style;
    ribbon->selected = -1;
    ribbon->shade = shade;
    ribbon->percent = percent;
    ribbon->growing = 1;
    ribbon->step = step;
    ribbon->elapsed = ribbon->duration = 0;
    for (channel = 0; channel < 4; channel++) {
        ribbon->color[channel] = color[channel];
        ribbon->end_color[channel] = color[channel];
    }
    func_000ff018(x, y, count, ribbon, style + 3, 1);
    if (start_extended == 0) {
        ribbon->visible = 5;
    } else {
        s32 total = ribbon->pairs * 2 - 2;
        RibbonTipSizes tip = D_801B4C78;
        s32 limit = total;
        limit = limit * ribbon->percent / 100;
        ribbon->visible = 0;
        for (;;) {
            if ((ribbon->visible + tip.count[style - 1]) * 2 < limit)
                ribbon->visible += 2;
            else
                break;
        }
        ribbon->growing = 0;
    }
    return ribbon;
}

int func_00100298(ScriptSlot *slot)
{
    unsigned char *state = D_801B3E20;
    int result = 0;

    if ((*(unsigned short *)(state + 0x444) != 0) &&
        (*(unsigned short *)(state + 0x460) != 0)) {
        result = *(unsigned short *)(state + 0x47C) != 0;
    }
    return result;
}

s32 func_001002c8(ScriptSlot *slot)
{
    WidgetScene *scene = WIDGET_SCENE;
    s32 r = 0;
    if (scene->tweens[0].counter < 130) {
        scene->tweens[0].counter++;
    } else {
        r = 1;
    }
    return r;
}

s32 func_001002f8(ScriptSlot *slot)
{
    WidgetScene *scene = WIDGET_SCENE;
    s32 r = 0;
    if (scene->tweens[1].counter < 120) {
        scene->tweens[1].counter += 2;
    } else {
        r = 1;
    }
    return r;
}

s32 func_00100328(ScriptSlot *slot)
{
    WidgetScene *scene = WIDGET_SCENE;
    func_000fd23c(&scene->cursor);
    scene->cursor.state = 1;
    scene->cursor.scale = 0;
    scene->cursor.x = 0;
    scene->cursor.z = 0;
    *(s32 *)&scene->cursor.unk02[2] = 0;
    scene->cursor.y = 15.0f;
    return 1;
}

int func_0010037c(ScriptSlot *slot)
{
    return (s16)WIDGET_SCENE->sparks[0].frame == 0;
}

int func_00100390(ScriptSlot *slot)
{
    return (s16)WIDGET_SCENE->sparks[0].frame != 0;
}

int func_001003a4(ScriptSlot *slot)
{
    return (s16)WIDGET_SCENE->sparks[1].frame == 0;
}

int func_001003b8(ScriptSlot *slot)
{
    return (s16)WIDGET_SCENE->sparks[1].frame != 0;
}

u8 D_801B4B88[8] = "{C12}";

const char D_801B4A54[20] = "{P%03d,%03d}";
