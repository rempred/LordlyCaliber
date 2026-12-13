/* Independent retail visual contexts. No character or attack mechanics read
 * these settings. Native tasks, cache reference counts and asset parsers remain
 * responsible for resource lifetimes. All maps are reset on slot allocation. */
#include "effect-state.h"

typedef struct {
    u16 references, type;
    u32 id;
    u8 reserved[12];
} EffectCacheEntry;
typedef struct {
    u8 position[12];
    u32 color;
} EffectVertex;
extern EffectCacheEntry *g_effect_cache;
extern int g_effect_cache_count;
extern void *g_effect_resource;
int func_0000ABE0(void *);
void lc_original_edit_task(void *, int);
void *lc_original_edit_task_alloc(u32, void *);
void *lc_original_edit_graphic(u32);
void *lc_original_edit_cache(int, int, int);
void *lc_original_edit_cache_alloc(void);
void *lc_original_edit_resource(int, int);
void *lc_original_edit_model(int);
void *lc_original_edit_texture(int);
void *lc_original_edit_material(int);
void *lc_original_edit_geometry(int);
void *lc_original_edit_frame(int);
void *lc_original_edit_strip(int);
void *lc_original_edit_texture_kind(int, int);
void *lc_original_edit_packet(void);
void *lc_original_edit_packet_callback(u32);
void *lc_original_edit_screen(void);
void *lc_original_edit_screen_callback(u32, int);
void lc_original_edit_scene_draw(void);
void lc_original_edit_screen_draw(int);
u32 lc_effect_color(u32, int, int, u32);
void lc_audio_tick(void);
static EffectHeader *config(int id) {
    EffectHeader *p;
    if (id < 1 || id > 254)
        return 0;
    p = lc_audio_base(lc_attack_settings[id].effect);
    return p && p->signature == 0x4c434658 && p->version == 0x30303032 ? p : 0;
}
static int index(void *p, void *base, int stride, int skip) {
    u32 offset = (u32)p - (u32)base - skip;
    return offset < (u32)(stride * 256) && offset % stride == 0 ? offset / stride : -1;
}
int lc_effect_push(void *p) {
    int id, old = lc_effect_state.active_id;
    lc_effect_state.active_id = 0;
    if (!p)
        return old; /* A retail effect has no custom resource namespace. */
    for (id = 1; id < 255; id++) {
        EffectHeader *raw = lc_attack_settings[id].effect;
        if (config(id) == p || (raw && raw->version == 0x30303033 && lc_audio_base(raw) == p)) {
            lc_effect_state.active_id = id;
            break;
        }
    }
    return old;
}
void lc_effect_pop(int old) {
    lc_effect_state.active_id = old;
}
void lc_effect_start(EffectHeader *p) {
    /* Reserved config words are RAM-only scratch; every submission resets them
     * after its visual delay, before the retail root creates its children. */
    if (p->signature == 0x4c434658 && p->version == 0x30303032) {
        p->data.visual.content.edits.elapsed = 0;
        p->data.visual.content.edits.running = 1;
    }
}
void lc_effect_bind_current(void *p) {
    int at = index(D_80220FE8, D_80220D84, sizeof(E03Task), 0);
    lc_effect_push(p);
    if (at >= 0)
        lc_effect_state.tasks[at] = lc_effect_state.active_id;
}
void lc_attack_edit_task(void *task, int state) {
    int at = index(task, D_80220D84, sizeof(E03Task), 0), old = lc_effect_state.active_id;
    if (at >= 0) {
        if (state == 256)
            lc_effect_state.tasks[at] = lc_effect_state.active_id;
        lc_effect_state.active_id = lc_effect_state.tasks[at];
    } else
        lc_effect_state.active_id = 0;
    lc_original_edit_task(task, state);
    lc_effect_state.active_id = old;
}
void *lc_attack_edit_task_alloc(u32 callback, void *parent) {
    /* Native creation invokes state256 inline, bypassing the dispatcher. */
    int owner = lc_effect_state.active_id, at;
    void *p = lc_original_edit_task_alloc(callback, parent);
    at = index(p, D_80220D84, sizeof(E03Task), 0);
    if (at >= 0)
        lc_effect_state.tasks[at] = owner;
    lc_effect_state.active_id = owner;
    return p;
}
static int graphic_call(u32 state, E03Pool94 *node) {
    int at = index(node, D_80220D6C, sizeof(E03Pool94), 0), old = lc_effect_state.active_id,
        result = 0;
    if (at >= 0) {
        lc_effect_state.active_id = lc_effect_state.graphics[at].id;
        result = lc_effect_state.graphics[at].callback(state, node);
    }
    lc_effect_state.active_id = old;
    return result;
}
void *lc_attack_edit_graphic(u32 callback) {
    E03Pool94 *p = lc_original_edit_graphic(callback);
    int at = index(p, D_80220D6C, sizeof(E03Pool94), 0);
    if (at >= 0) {
        lc_effect_state.graphics[at].id = lc_effect_state.active_id;
        lc_effect_state.graphics[at].callback = (E03Callback94)callback;
        if (lc_effect_state.active_id)
            p->callback_04 = graphic_call;
    }
    return p;
}
static int named(int id) {
    return config(lc_effect_state.active_id) && id > 0 && id < 65536
               ? (lc_effect_state.active_id << 16) | id
               : id;
}
void *lc_attack_edit_cache_alloc(void) {
    void *p = lc_original_edit_cache_alloc();
    int at = index(p, g_effect_cache, sizeof(EffectCacheEntry), 0);
    if (at >= 0)
        lc_effect_state.cache[at] =
            config(lc_effect_state.active_id) ? lc_effect_state.active_id : 0;
    return p;
}
void *lc_attack_edit_cache(int type, int id, int extra) {
    int i, count = g_effect_cache_count;
    EffectCacheEntry *p = g_effect_cache;
    /* Hook the common entry lookup, also used by release-by-ID, rather than
     * only the pointer getter. Native preloaders fill entries inline: preserve
     * their insertion/refcounts, then qualify keys before lookup or release. */
    if (count <= 256)
        for (i = 0; i < count; i++, p++)
            if (lc_effect_state.cache[i] && p->references && p->type >= 3 && p->type <= 8 &&
                p->id > 0 && p->id < 65536)
                p->id |= lc_effect_state.cache[i] << 16;
    return lc_original_edit_cache(type, type >= 3 && type <= 8 ? named(id) : id, extra);
}
void *lc_attack_edit_model(int id) {
    return lc_original_edit_model(named(id));
}
void *lc_attack_edit_texture(int id) {
    return lc_original_edit_texture(named(id));
}
void *lc_attack_edit_material(int id) {
    return lc_original_edit_material(named(id));
}
void *lc_attack_edit_geometry(int id) {
    return lc_original_edit_geometry(named(id));
}
void *lc_attack_edit_frame(int id) {
    return lc_original_edit_frame(named(id));
}
void *lc_attack_edit_strip(int id) {
    return lc_original_edit_strip(named(id));
}
void *lc_attack_edit_texture_kind(int type, int id) {
    return lc_original_edit_texture_kind(type, type >= 3 && type <= 8 ? named(id) : id);
}
void *lc_attack_edit_resource(int type, int id) {
    EffectHeader *c;
    EffectArtwork *row;
    u8 *data;
    u32 *words;
    int size, i, j, art_hue = 0;
    u32 key, art_color = 0;
    if (type >= 3 && type <= 8)
        id = named(id);
    c = config((u32)id >> 16);
    data = lc_original_edit_resource(type, c ? id & 65535 : id);
    if (!c || !data || (type != 4 && type != 7 && type != 8 && type != 6))
        return data;
    size = func_0000ABE0(g_effect_resource);
    words = (u32 *)data;
    if (size < 4 || size > 1024 * 1024 || size % 4)
        return data;
    if (type == 6) {
        /* Retail model243 (effect94) has seven untextured, precoloured meshes.
         * Its packet preset802202D0 clears lighting and uses SHADE colour.
         * Other geometry can contain normals in these bytes: preserve it. */
        int mesh = id & 65535, at, count;
        if (c->data.visual.content.edits.color_mode && mesh >= 647 && mesh <= 653 && size >= 8 &&
            words[0] >> 24 == 1 && words[1] >> 24 == 14) {
            at = words[1] & 0xffffff;
            count = (words[0] >> 12) & 255;
            if (at >= 8 && count > 0 && at + count * sizeof(EffectVertex) <= size) {
                EffectVertex *vertices = (EffectVertex *)(data + at);
                for (i = 0; i < count; i++)
                    vertices[i].color = lc_effect_color(
                        vertices[i].color, c->data.visual.content.edits.color_mode,
                        c->data.visual.content.edits.hue, c->data.visual.content.edits.color);
            }
        }
        return data;
    }
    key = (type << 16) | (id & 65535);
    for (i = 0; i < c->data.visual.content.edits.count; i++) {
        row = &c->data.visual.content.edits.artwork[i];
        if (row->key == key && row->size == (u32)size) {
            for (j = 0; j < size; j++)
                data[j] = ((u8 *)c)[row->offset + j];
            art_hue = row->hue;
            art_color = row->color;
            break;
        }
    }
    if (c->data.visual.content.edits.color_mode)
        for (i = 0; i < size / 4; i++)
            words[i] = lc_effect_color(words[i], c->data.visual.content.edits.color_mode,
                                       c->data.visual.content.edits.hue,
                                       c->data.visual.content.edits.color);
    if (art_color || art_hue)
        for (i = 0; i < size / 4; i++)
            words[i] = lc_effect_color(words[i], art_color ? 2 : 1, art_hue, art_color - 1);
    return data;
}
void *lc_attack_edit_packet(void) {
    void *p = lc_original_edit_packet();
    int at = index(p, D_80220D58, sizeof(E03Pool80), 4);
    if (at >= 0)
        lc_effect_state.packets[at] = lc_effect_state.active_id;
    return p;
}
void *lc_attack_edit_packet_callback(u32 callback) {
    void *p = lc_original_edit_packet_callback(callback);
    int at = index(p, D_80220D58, sizeof(E03Pool80), 4);
    if (at >= 0)
        lc_effect_state.packets[at] = lc_effect_state.active_id;
    return p;
}
void *lc_attack_edit_screen(void) {
    void *p = lc_original_edit_screen();
    int at = index(p, D_80220DA8, sizeof(E03RenderRecord), 0);
    if (at >= 0)
        lc_effect_state.screens[at] = lc_effect_state.active_id;
    return p;
}
void *lc_attack_edit_screen_callback(u32 callback, int layer) {
    void *p = lc_original_edit_screen_callback(callback, layer);
    int at = index(p, D_80220DA8, sizeof(E03RenderRecord), 0);
    if (at >= 0)
        lc_effect_state.screens[at] = lc_effect_state.active_id;
    return p;
}
static void viewport(EffectViewport *p) {
    u32 *out = g_display_list_cursor;
    out[0] = 0xdc080008;
    out[1] = (u32)p;
    g_display_list_cursor = out + 2;
}
static int coordinate(int value, int centre, int scale, int offset) {
    return (value - centre) * scale / 100 + centre + offset * 4;
}
static int clamp(int value, int maximum) {
    return value < 0 ? 0 : value > maximum ? maximum : value;
}
static void motion(EffectHeader *c, int *x, int *y) {
    int elapsed, t, mode, duration = c->data.visual.layout.motion.duration;
    *x = c->data.visual.content.edits.x;
    *y = c->data.visual.content.edits.y;
    if (!duration || !c->data.visual.content.edits.running)
        return;
    elapsed = (int)c->data.visual.content.edits.elapsed - (int)c->data.visual.layout.motion.start;
    if (elapsed < 0)
        return;
    t = duration <= 1 ? 1000 : clamp(elapsed * 1000 / (duration - 1), 1000);
    mode = c->data.visual.frames_or_easing;
    if (mode == 1)
        t = t * t / 1000;
    else if (mode == 2)
        t = 1000 - (1000 - t) * (1000 - t) / 1000;
    else if (mode == 3)
        t = t * t * (3000 - 2 * t) / 1000000;
    *x += (c->data.visual.x - *x) * t / 1000;
    *y += (c->data.visual.y - *y) * t / 1000;
}
static void moving_viewport(EffectHeader *c, int x, int y) {
    u32 *out = g_display_list_cursor;
    EffectViewport *view = (EffectViewport *)(out + 2);
    /* Keep the viewport in this frame's display list, not mutable shared RAM:
     * the RSP can still be reading the previous frame. Branch over its data. */
    out[0] = 0xde010000;
    out[1] = (u32)(out + 6);
    *view = c->data.visual.content.edits.viewport;
    view->translation[0] = 640 + x * 4;
    view->translation[1] = 480 + y * 4;
    out[6] = 0xdc080008;
    out[7] = (u32)view;
    g_display_list_cursor = out + 8;
}
static void appearance(u32 *first, u32 *end, EffectHeader *c) {
    int scale = c->data.visual.content.edits.scale, dx = c->data.visual.content.edits.x,
        dy = c->data.visual.content.edits.y, op;
    int left, top, right, bottom, x, y, s, t, ds, dt;
    if (end < first || end - first > 65536)
        return;
    motion(c, &dx, &dy);
    for (; first + 1 < end; first += 2) {
        op = first[0] >> 24;
        if ((op == 0xfa || op == 0xfb) && c->data.visual.content.edits.color_mode)
            first[1] = lc_effect_color(first[1], c->data.visual.content.edits.color_mode,
                                       c->data.visual.content.edits.hue,
                                       c->data.visual.content.edits.color);
        if ((scale != 100 || dx || dy) && (op == 0xe4 || op == 0xe5 || op == 0xf6)) {
            left = coordinate((first[1] >> 12) & 4095, 640, scale, dx);
            top = coordinate(first[1] & 4095, 480, scale, dy);
            right = coordinate((first[0] >> 12) & 4095, 640, scale, dx);
            bottom = coordinate(first[0] & 4095, 480, scale, dy);
            x = clamp(left, 1280);
            y = clamp(top, 960);
            first[0] = (first[0] & 0xff000000) | (clamp(right, 1280) << 12) | clamp(bottom, 960);
            first[1] = (first[1] & 0xff000000) | (x << 12) | y;
            if (op != 0xf6 && first + 5 < end && first[2] >> 24 == 0xe1 && first[4] >> 24 == 0xf1) {
                ds = (s16)(first[5] >> 16) * 100 / scale;
                dt = (s16)first[5] * 100 / scale;
                s = (s16)(first[3] >> 16) + (op == 0xe5 ? y - top : x - left) * ds / 128;
                t = (s16)first[3] + (op == 0xe5 ? x - left : y - top) * dt / 128;
                first[3] = ((u32)(u16)s << 16) | (u16)t;
                first[5] = ((u32)(u16)ds << 16) | (u16)dt;
            }
        }
    }
}
static int draw(void *node, int screen) {
    int at = screen ? index(node, D_80220DA8, sizeof(E03RenderRecord), 0)
                    : index(node, D_80220D58, sizeof(E03Pool80), 4);
    int old = lc_effect_state.active_id, changed, result, dx = 0, dy = 0;
    EffectHeader *c;
    u32 *first;
    if (at < 0)
        return 0;
    lc_effect_state.active_id = screen ? lc_effect_state.screens[at] : lc_effect_state.packets[at];
    c = config(lc_effect_state.active_id);
    if (c)
        motion(c, &dx, &dy);
    changed = c && (c->data.visual.content.edits.scale != 100 || dx || dy);
    if (changed) {
        if (c->data.visual.layout.motion.duration)
            moving_viewport(c, dx, dy);
        else
            viewport(&c->data.visual.content.edits.viewport);
    }
    first = g_display_list_cursor;
    if (screen) {
        lc_effect_state.screen_draw[at](node);
        result = 0;
    } else
        result = lc_effect_state.packet_draw[at](node);
    if (c)
        appearance(first, g_display_list_cursor, c);
    if (changed)
        viewport(&c->data.visual.content.edits.original);
    lc_effect_state.active_id = old;
    return result;
}
static int packet_draw(void *p) {
    return draw(p, 0);
}
static void screen_draw(E03RenderRecord *p) {
    draw(p, 1);
}
void lc_attack_edit_scene_draw(void) {
    int i, count = D_80220D54;
    E03Pool80 *base = D_80220D58;
    if (count > 256) {
        lc_original_edit_scene_draw();
        return;
    }
    for (i = 0; i < count; i++) {
        if (lc_effect_state.packets[i] && base[i].field_04) {
            lc_effect_state.packet_draw[i] = (DrawCallback)base[i].field_04;
            base[i].field_04 = (u32)packet_draw;
        }
    }
    lc_original_edit_scene_draw();
    for (i = 0; i < count; i++)
        if (base[i].field_04 == (u32)packet_draw)
            base[i].field_04 = (u32)lc_effect_state.packet_draw[i];
}
void lc_attack_edit_screen_draw(int layer) {
    int i, count = D_80220DA4;
    E03RenderRecord *base = D_80220DA8;
    if (count > 256) {
        lc_original_edit_screen_draw(layer);
        return;
    }
    for (i = 0; i < count; i++) {
        if (lc_effect_state.screens[i] && base[i].callback_04) {
            lc_effect_state.screen_draw[i] = base[i].callback_04;
            base[i].callback_04 = screen_draw;
        }
    }
    lc_original_edit_screen_draw(layer);
    for (i = 0; i < count; i++)
        if (base[i].callback_04 == screen_draw)
            base[i].callback_04 = lc_effect_state.screen_draw[i];
    if (layer == 1)
        for (i = 1; i < 255; i++) {
            EffectHeader *c = config(i);
            if (c && c->data.visual.layout.motion.duration &&
                c->data.visual.content.edits.running && c->data.visual.content.edits.elapsed < 600)
                c->data.visual.content.edits.elapsed++;
        }
    if (layer == 1)
        lc_audio_tick();
}
