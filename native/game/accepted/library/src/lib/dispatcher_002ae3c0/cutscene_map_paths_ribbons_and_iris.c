/*
 * Resolve map path points from coordinates or sprite slots and control
 * the growth of up to twenty ribbons. Advance the iris transition and
 * switch the displayed layers at its endpoints.
 */
#include "common/types.h"
#include "game/boot_euler_matrix.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_scene.h"
#include "game/dispatch_path.h"
#include "game/dispatch_ribbon.h"
#include "game/loader_2447a0_vertex.h"
#include "game/loader_scene.h"
#include "game/resource_dispatcher.h"

typedef struct {
    u8 field00[0x24];
    s32 x, y, slot, bank, cursor, field38, field3C;
    s16 angle, state, field44;
    u8 field46[6], variant;
} DispatchEdge;

typedef float f32;

typedef struct {
    u8 field00[0x40];
    s32 field40[3];
    u8 field4C[0x818 - 0x4C];
    f32 scale_x, scale_y;
    u8 field820[3], pad823;
    s32 count;
    u8 field828[0x83B - 0x828];
    u8 field83B, pad83C[4], field840;
} DispatchRibbonState;

#define RIBBON_STATE ((DispatchRibbonState *)g_cutscene_dispatch_state)

typedef struct { s32 slot, x, y; } DispatchPoint;

typedef struct {
    s32 t;
    s32 n;
    s16 x0;
    s16 y0;
    s16 x1;
    s16 y1;
    s16 unk10;
    s16 arg;
} Lerp2B5;

typedef struct {
    s32 current, limit;
    s16 bounds[4];
    s16 field10, field12;
    u8 mode, index;
    u8 pad[2];
} DispatchBounds;

#include "game/dispatch_edges.h"
extern RibbonTipSizes D_80243D00;
extern u16 D_800E8100;
extern u8 D_8022A996;
extern s32 D_8022A9F0[][2];
extern u8 D_801969B0[];
extern const double D_80243D10;
extern const double D_80243D18;
extern const double D_80243D20;
extern s32 D_8022AB48[][2];
extern u8 D_8022A997;
extern const double D_80243D28;
extern const double D_80243D30;

void func_002B7D28(u8 *o);
void *resource_free(void *ptr);
void func_00019e10(void);
void * resource_alloc_tree_scan(u32);
u32 resource_read_header_size(u32 handle);
void *resource_dma_read(void *dst, u32 handle);
u32 func_0000ABE0(const u8 *buffer);
unsigned int boot_lzss_decompress(unsigned char *, const unsigned char *);
void *resource_alloc(u32 bytes);
void func_0029D468(u16 *vertex, s16 x, s16 y, s32 alpha);
void func_002B3D9C(void);
void func_002B47D0(void);
void func_002B3D30(void);
void func_002B461C(void);
void func_002B3F08(void);
void func_002A1EC4(float *out_x, float *out_y, s16 samples, s16 count, float *x, float *y);
float func_0002d3e0(float, float);
s32 func_0029A7C4(u8 id, s32 a, s32 b, s32 c, s32 d, s32 e, s32 f, s32 g, s32 h);
void *func_0002CD70(void *, int, unsigned int);
s32 func_002A13EC(s32 a, s32 b, s32 c, s32 d);
s32 func_002a3198(s32 bank, s32 state, s32 cursor, s32 variant,
                         u8 *value0, u8 *value1, u8 *value2);

void func_002B56A8(s32 k, s32 keep);

inline s32 func_002B5230(u8 *data, s32 buffer)
{
    DispatchRibbon *ribbon = (DispatchRibbon *)data;
    RibbonVertex *vertex = ribbon->vertices[buffer];
    u8 frame = ribbon->fields86[0];
    RibbonVertex *end;

    if (frame != 0) {
        end = vertex + (s32)(ribbon->vertex_bytes >> 4) / 30 * frame;
    next_pair:
        if (vertex < end) {
            (vertex++)->color[3] = 0;
            (vertex++)->color[3] = 0;
            goto next_pair;
        }
    }
    return 0;
}

void func_002B529C(void) {
    RibbonTipSizes sizes = D_80243D00;
    s32 i;
    if (g_cutscene_dispatch_state == ((void *)0)) {
        return;
    }
    if (RIBBON_STATE->count > 0) {
        if (RIBBON_STATE->field83B == 0) {
            for (i = 0; i < RIBBON_STATE->count; i++) {
                if (i >= RIBBON_STATE->count - 3) {
                    s32 k = i - i / 3 * 3;
                    if (RIBBON_STATE->field40[k] != 0 && RIBBON_STATE->field820[k] > 20) {
                        RIBBON_STATE->field820[k] -= 20;
                    }
                }
            }
        }
        if (RIBBON_STATE->count > 0 && RIBBON_STATE->field83B != 0) {
            for (i = RIBBON_STATE->count; i >= 0; i--) {
                s32 k;
                if (i == RIBBON_STATE->count - 4) {
                    break;
                }
                k = i - i / 3 * 3;
                if (RIBBON_STATE->field40[k] != 0 && RIBBON_STATE->field820[k] > 20) {
                    RIBBON_STATE->field820[k] -= 20;
                }
            }
        }
    }
    for (i = 0; i < 20; i++) {
        DispatchRibbon *ribbon = (&g_cutscene_scene_manager->scores)[i];
        s32 limit;
        s32 current;
        u8 tipIndex;
        if (ribbon == ((void *)0)) {
            continue;
        }
        func_002B7D28((u8 *)ribbon);
        limit = ribbon->pairs * 2 - 2;
        tipIndex = ribbon->tip_style - 1;
        current = ribbon->visible * 2;
        if (ribbon->selected != -1) {
            limit = ribbon->point_index[ribbon->selected] * 2 - 2;
        } else if (ribbon->percent != -1) {
            limit = limit * ribbon->percent / 100;
        }
        if (current + sizes.count[tipIndex] * 2 < limit) {
            ribbon->visible += 2;
        } else {
            ribbon->growing = 0;
        }
        if (ribbon->fields86[0] != 0) {
            if (++ribbon->fields86[0] == 30) {
                func_002B56A8(i, 0);
            }
        }
    }
    if (RIBBON_STATE->field840 == 1 && (D_800E8100 & 0x1000)) {
        RIBBON_STATE->field840 = 2;
    }
}

void func_002B555C(void) {
    s32 i;
    for (i = 0; i < 20; i++) {
        u8 *o = (u8 *)(&g_cutscene_scene_manager->scores)[i];
        if (o != ((void *)0)) {
            CombatDrawCommand *g = g_display_list_cursor;
            g->first = 0xDE000000;
            g->second = (u32)D_8022A9F0;
            g_display_list_cursor = g + 1;
            func_002B8394((DispatchRibbon *)o, &g_display_list_cursor, (RibbonMatrix **)D_801969B0, D_8022A996, RIBBON_STATE->scale_x,
                                     RIBBON_STATE->scale_y);
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8022A9F0);
            func_002B5230(o, D_8022A996);
        }
    }
}

void func_002B56A8(s32 k, s32 keep) {
    s32 i;
    s32 end;
    DispatchRibbon *ribbon;
    if (k == -1) {
        k = 0;
        end = 20;
    } else {
        end = k + 1;
    }
    for (i = k; i < end; i++) {
        ribbon = (&g_cutscene_scene_manager->scores)[i];
        if (ribbon != ((void *)0)) {
            if (keep == 1) {
                ribbon->fields86[0] = 1;
            } else {
                func_00019e10();
                resource_free(ribbon->vertices[0]);
                resource_free(ribbon->vertices[1]);
                resource_free(ribbon->base);
                resource_free(ribbon);
                (&g_cutscene_scene_manager->scores)[i] = ((void *)0);
            }
        }
    }
}

void func_002B578C(s32 i, s32 percent, s32 selected) {
    DispatchRibbon *ribbon = (&g_cutscene_scene_manager->scores)[i];
    if (selected != -1) {
        ribbon->selected = selected;
    } else if (percent != -1) {
        ribbon->percent = percent;
    }
}

s32 func_002B57C4(s32 slot)
{
    DispatchRibbon *record = (&g_cutscene_scene_manager->scores)[slot];
    return record->growing;
}

s32 func_002B57E0(s32 i, s32 j, void **out) {
    u32 *t;
    u32 h;
    s32 n;
    t = resource_alloc_tree_scan(resource_read_header_size(0x1A8D7A6));
    resource_dma_read(t, 0x1A8D7A6);
    h = t[i];
    resource_free(t);
    t = resource_alloc_tree_scan(resource_read_header_size(h));
    resource_dma_read(t, h);
    h = t[j];
    resource_free(t);
    t = resource_alloc_tree_scan(resource_read_header_size(h));
    resource_dma_read(t, h);
    n = func_0000ABE0((u8 *)t);
    boot_lzss_decompress(*out = resource_alloc_tree_scan(n), (const u8 *)t);
    resource_free(t);
    return n;
}

static __inline__ s32 read_point_table(s32 group, s32 entry, DispatchPoint **output)
{
    u32 *table;
    u32 key;
    s32 size;
    table = resource_alloc_tree_scan(resource_read_header_size(0x1A8D7A6));
    resource_dma_read(table, 0x1A8D7A6);
    key = table[group];
    resource_free(table);
    table = resource_alloc_tree_scan(resource_read_header_size(key));
    resource_dma_read(table, key);
    key = table[entry];
    resource_free(table);
    table = resource_alloc_tree_scan(resource_read_header_size(key));
    resource_dma_read(table, key);
    size = func_0000ABE0((u8 *)table);
    *output = resource_alloc_tree_scan(size);
    boot_lzss_decompress((u8 *)*output, (const u8 *)table);
    resource_free(table);
    return size;
}

s32 func_002B58E0(float **point_x, float **point_y, s32 group, s32 entry)
{
    struct { float *x, *y; } outputs;
    DispatchPoint *points;
    s32 count, size;
    s32 index;
    outputs.x = *point_x;
    outputs.y = *point_y;
    size = read_point_table(group, entry, &points);
    count = size;
    count /= 12;
    for (index = 0; index < count; index++) {
        if (points[index].slot == -1) {
            outputs.x[index] = points[index].x;
            outputs.y[index] = points[index].y;
        } else {
            DispatchEdge *edge = g_cutscene_scene_manager->edge_records[points[index].slot];
            if (edge) {
                outputs.x[index] = edge->x;
                outputs.y[index] = edge->y;
            }
        }
    }
    resource_free(points);
    return count;
}

void func_002B5AA8(s32 slot, s32 group, s32 entry, s32 percent, s32 selected,
                   s32 tip, s32 color, s32 extended, s32 shade)
{
    struct {float *x, *y;} points;
    DispatchRibbon *ribbon;
    s32 count, limit;
    points.x = resource_alloc_tree_scan(80);
    points.y = resource_alloc_tree_scan(80);
    if ((&g_cutscene_scene_manager->scores)[slot]) {
        ribbon = (DispatchRibbon *)(&g_cutscene_scene_manager->scores)[slot];
        func_00019e10();
        resource_free(ribbon->vertices[0]);
        resource_free(ribbon->vertices[1]);
        resource_free(ribbon->base);
        resource_free(ribbon);
    }
    ribbon = resource_alloc(sizeof(*ribbon));
    (&g_cutscene_scene_manager->scores)[slot] = ribbon;
    bzero(ribbon, sizeof(*ribbon));
    count = func_002B58E0(&points.x, &points.y, group, entry);
    ribbon->first_x = points.x[0]; ribbon->first_y = points.y[0];
    ribbon->last_x = points.x[count - 1]; ribbon->last_y = points.y[count - 1];
    ribbon->tip_style = tip; ribbon->color_style = color;
    ribbon->shade = shade;
    ribbon->percent = percent; ribbon->selected = selected;
    ribbon->growing = 1;
    func_002B7424(points.x, points.y, count, ribbon, tip + 3, 0);
    if (!extended) {
        ribbon->visible = 5;
    } else {
        RibbonTipSizes sizes;
        limit = ribbon->pairs * 2 - 2;
        sizes = D_80243D00;
        ribbon->visible = 0;
        if (ribbon->selected != -1)
            limit = ribbon->point_index[ribbon->selected] * 2 - 2;
        else if (ribbon->percent != -1)
            limit = limit * ribbon->percent / 100;
        while (1) {
            s32 end = (ribbon->visible + sizes.count[tip - 1]) * 2;
            if (end < limit) { ribbon->visible += 2; continue; }
            break;
        }
        ribbon->growing = 0;
    }
    resource_free(points.x); resource_free(points.y);
}

s32 func_002B5D58(void) {
    DispatchBounds *bounds = g_cutscene_scene_manager->field_1A44;
    if (bounds != ((void *)0)) {
        return bounds->current <= bounds->limit;
    }
    return 0;
}

static void func_002B5D8C(s32 radiusX, s32 radiusY, s32 centerX, s32 centerY, s32 alpha)
{
    s16 x[4], y[4];
    s32 degrees;
    Loader244Vertex *first = D_80197178;
    for (degrees = 0; degrees <= 360; degrees += 12) {
        float angle = degrees * D_80243D18 / D_80243D20;
        float cosine = func_00020bf0(angle);
        float sine = sinf(angle);
        x[0] = (s16)radiusX * cosine;
        y[0] = (s16)radiusY * sine;
        x[1] = ((s16)radiusX * cosine) * D_80243D10;
        y[1] = ((s16)radiusY * sine) * D_80243D10;
        x[2] = (320.0f * cosine) * 2.0f;
        y[2] = (240.0f * sine) * 2.0f;
        func_0029D468((u16 *)D_80197178++, x[0] + centerX, y[0] + centerY, 0);
        func_0029D468((u16 *)D_80197178++, x[1] + centerX, y[1] + centerY, alpha);
        func_0029D468((u16 *)D_80197178++, x[2] + centerX, y[2] + centerY, alpha);
    }
    for (degrees = 0; degrees < 360; degrees += 12) {
        COMBAT_DRAW_PAIR(0x0100600C, (u32)first);
        COMBAT_DRAW_PAIR(0x06000208, 0x00080600);
        COMBAT_DRAW_PAIR(0x06020408, 0x00040A08);
        first += 3;
    }
}

void func_002B6030(Lerp2B5 *l) {
    s32 r = l->n - l->t;
    func_002B5D8C(l->x0 * r / l->n, l->y0 * r / l->n, l->x1 * l->t / l->n, l->y1 * l->t / l->n, l->arg);
}

void func_002B616C(s32 layer) {
    DispatchBounds *bounds = g_cutscene_scene_manager->field_1A44;
    s32 t;
    s32 n;
    if (bounds == ((void *)0) || layer != bounds->index) {
        return;
    }
    {
        CombatDrawCommand *g = g_display_list_cursor;
        g->first = 0xDE000000;
        g->second = (u32)D_8022AB48;
        t = bounds->current;
        n = bounds->limit;
        g_display_list_cursor = g + 1;
    }
    if (t < n) {
        func_002B5D8C(bounds->bounds[0] * (n - t) / n, bounds->bounds[1] * (n - t) / n,
                                 bounds->bounds[2] * t / n, bounds->bounds[3] * t / n, bounds->field12);
    } else {
        Loader244Vertex *v = D_80197178;
        func_0029D468((u16 *)D_80197178++, -0x140, -0xF0, bounds->field12);
        func_0029D468((u16 *)D_80197178++, -0x140, 0xF0, bounds->field12);
        func_0029D468((u16 *)D_80197178++, 0x140, 0xF0, bounds->field12);
        func_0029D468((u16 *)D_80197178++, 0x140, -0xF0, bounds->field12);
        COMBAT_DRAW_PAIR(0x01004008, (u32)v);
        COMBAT_DRAW_PAIR(0x06000602, 0x00060402);
    }
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8022A9F0);
}

void func_002B6410(void) {
    DispatchBounds *bounds = g_cutscene_scene_manager->field_1A44;
    if (bounds != ((void *)0)) {
        if (bounds->mode == 0) {
            if (bounds->current > bounds->limit) {
                return;
            }
            if (bounds->current == bounds->limit) {
                func_002B3D9C();
            }
            bounds->current++;
        } else {
            if (bounds->current == 0) {
                func_002B47D0();
                resource_free(bounds);
                g_cutscene_scene_manager->field_1A44 = ((void *)0);
                return;
            }
            bounds->current--;
        }
    }
}

void func_002B64AC(s32 left, s32 top, s32 right, s32 bottom, s32 field10, s32 field12,
                   s32 limit, s32 mode, s32 unused)
{
    DispatchBounds *bounds;
    if (g_cutscene_scene_manager->field_1A44 == 0) {
        bounds = resource_alloc(sizeof(*bounds));
        g_cutscene_scene_manager->field_1A44 = bounds;
    } else {
        bounds = (DispatchBounds *)g_cutscene_scene_manager->field_1A44;
    }
    bounds->bounds[0] = left;
    bounds->bounds[1] = top;
    bounds->bounds[2] = right;
    bounds->bounds[3] = bottom;
    if (mode == 0) {
        bounds->current = 0;
        bounds->limit = limit;
    } else {
        bounds->current = limit;
        bounds->limit = limit;
    }
    bounds->mode = mode;
    bounds->field10 = field10;
    bounds->field12 = field12;
    bounds->index = D_8022A997 - 2;
    if (mode == 0) {
        func_002B3D30();
        func_002B461C();
    }
    if (mode == 1) func_002B3F08();
}

void func_002B65B8(s32 *record, float *point_x, float *point_y, s32 count,
                   s32 anchor_count, float *anchor_x, float *anchor_y)
{
    s32 index;
    record[8] = 0;
    ((s32 *)((u32)record + (anchor_count << 2)))[7] = count - 1;
    for (index = 1; index < anchor_count - 1; index++) {
        record[8 + index] = func_002B6F40(anchor_x[index], anchor_y[index],
                                        point_x, point_y, count);
    }
}

void func_002B669C(float *x, float *y, s32 count, DispatchPath *path)
{
    float *samples_x = resource_alloc_tree_scan(400 * sizeof(float));
    float *samples_y = resource_alloc_tree_scan(400 * sizeof(float));
    s32 half, index, samples;
    float length, angle;
    func_002A1EC4(samples_x, samples_y, 400, count, x, y);
    length = func_002B6FE4(samples_x, samples_y, 400);
    half = (s32)length / 2;
    path->length = length;
    resource_free(samples_x);
    resource_free(samples_y);
    samples = half * 2;
    path->x = resource_alloc(samples * sizeof(float));
    path->y = resource_alloc(samples * sizeof(float));
    func_002A1EC4(path->x, path->y, samples, count, x, y);
    path->anchors[0] = 0;
    path->anchors[count - 1] = samples - 1;
    for (index = 1; index < count - 1; index++) {
        path->anchors[index] = func_002B6F40(x[index], y[index], samples_x, samples_y, samples);
    }
    angle = func_0002d3e0(path->x[2] - path->x[0], path->y[2] - path->y[0]) * D_80243D28 / D_80243D30;
    path->count = half * 2;
    path->angle = angle;
}

inline void func_002B68B4(s32 s) {
    s32 i;
    s32 end;
    if (s == -1) {
        s = 0;
        end = 20;
    } else {
        end = s + 1;
    }
    for (i = s; i < end; i++) {
        DispatchPath *e = g_cutscene_scene_manager->field_1B38[i];
        if (e != ((void *)0)) {
            resource_free(e->x);
            resource_free(e->y);
            resource_free(e);
            g_cutscene_scene_manager->field_1B38[i] = ((void *)0);
        }
    }
}

static __inline__ u32 read_key(u32 key, s32 index)
{
    u32 *table = resource_alloc_tree_scan(resource_read_header_size(key));
    resource_dma_read(table, key);
    key = table[index];
    resource_free(table);
    return key;
}

static __inline__ s32 read_selected_point_table(s32 group, s32 entry, DispatchPoint **output)
{
    u32 *table;
    u32 key;
    s32 size;
    key = read_key(0x1A8D7A6, group);
    key = read_key(key, entry);
    table = resource_alloc_tree_scan(resource_read_header_size(key));
    resource_dma_read(table, key);
    size = func_0000ABE0((u8 *)table);
    *output = resource_alloc_tree_scan(size);
    boot_lzss_decompress((u8 *)*output, (const u8 *)table);
    resource_free(table);
    return size;
}

static __inline__ void release_paths(s32 slot)
{
    DispatchPath *record;
    s32 range_start, range_end, i;
    if (slot == -1) { range_start = 0; range_end = 20; }
    else { range_start = slot; range_end = slot + 1; }
    for (i = range_start; i < range_end; i++) {
        record = g_cutscene_scene_manager->field_1B38[i];
        if (record) {
            resource_free(record->x);
            resource_free(record->y);
            resource_free(record);
            g_cutscene_scene_manager->field_1B38[i] = 0;
        }
    }
}

static void func_002B6964(s32 slot, s32 group, s32 entry, s32 percent, s32 selected)
{
    struct {float *x, *y;} outputs;
    DispatchPoint *points;
    DispatchPath *record;
    s32 i, count;
    outputs.x = resource_alloc_tree_scan(80);
    outputs.y = resource_alloc_tree_scan(80);
    if (g_cutscene_scene_manager->field_1B38[slot]) {
        release_paths(slot);
    }
    record = resource_alloc(0x70);
    g_cutscene_scene_manager->field_1B38[slot] = record;
    bzero(record, 0x70);
    count = read_selected_point_table(group, entry, &points);
    count /= 12;

    for (i = 0; i < count; i++) {
        if (points[i].slot == -1) {
            outputs.x[i] = points[i].x;
            outputs.y[i] = points[i].y;
        } else {
            DispatchEdge *edge = g_cutscene_scene_manager->edge_records[points[i].slot];
            if (edge) {
                outputs.x[i] = edge->x;
                outputs.y[i] = edge->y;
            }
        }
    }
    record->endpoints[0] = outputs.x[0];
    record->endpoints[1] = outputs.y[0];
    record->endpoints[2] = outputs.x[count - 1];
    record->endpoints[3] = outputs.y[count - 1];
    record->percent = percent;
    record->selected = selected;
    record->fields1C[1] = 1;
    func_002B669C(outputs.x, outputs.y, count, record);
    resource_free(outputs.x);
    resource_free(outputs.y);
    resource_free(points);
}

void func_002B6CD0(u8 id, s32 a, s32 b, s32 c, s32 d, s32 e, s32 h, s32 sel, s32 slot, s32 flag) {
    DispatchEdge *edge;
    if (flag == -1) {
        func_0029A7C4(id, a, b, 0, d, e, 1, 100, c);
    }
    edge = g_cutscene_scene_manager->edge_records[id];
    if (slot == -1) {
        edge->angle = h;
        return;
    }
    if (sel == -1 && (&g_cutscene_scene_manager->scores)[slot] != ((void *)0)) {
        edge->angle = ((DispatchRibbon *)(&g_cutscene_scene_manager->scores)[slot])->first_angle;
        return;
    }
    func_002B6964(0x13, sel, slot, 100, -1);
    edge->angle = ((DispatchPath *)g_cutscene_scene_manager->field_1B38[0x13])->angle;
    func_002B68B4(0x13);
}

void func_002B6E30(u8 slot, s32 bank, s32 field44, s32 variant) {
    DispatchEdge *edge = g_cutscene_scene_manager->edge_records[slot];
    edge->slot = slot;
    if (bank != -1) {
        edge->bank = bank;
    }
    if (field44 != -1) {
        edge->field44 = field44;
    }
    edge->state = func_002A13EC(edge->bank, edge->field44, 0, 0);
    edge->variant = variant;
    edge->field38 = 0;
    edge->field3C = 0;
    edge->cursor = -1;
    func_0002CD70(edge, 0xFF, 0x10);
    bzero(edge->field00 + 0x10, 0x10);
    func_0029E7E0((u8 *)edge);
}

s32 func_002B6EDC(s32 slot)
{
    DispatchEdge *edge = g_cutscene_scene_manager->edge_records[slot];
    u8 value0, value1, value2;

    return (u8)func_002a3198(edge->bank, edge->state,
                             edge->cursor, edge->variant,
                             &value0, &value1, &value2);
}
