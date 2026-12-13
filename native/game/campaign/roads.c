/* Editor-owned world connections. Original road flags keep their saved meaning.
 * Added roads are open when both endpoints are visible. The native route walker
 * consumes at most seven new bends per section. Display dots follow the full path. */
#include "common/types.h"

typedef struct {
    s16 x, y;
} Point;
typedef struct {
    Point position;
    const char *name;
} Location;
typedef struct {
    u8 from, to;
} Road;
typedef struct {
    u8 palette[32], pixels[128];
} IconFrame;
typedef struct {
    u8 prefix[0xa0], palette[32];
    u8 gapC0[0x4c0 - 0xc0], pixels[48];
} RoadDotArtwork;
typedef struct {
    u32 castle;
    const IconFrame *active, *inactive;
} Icon;
typedef struct {
    u8 header[48];
    const Icon *icons;
    u8 index[40];
} CampaignArtwork;
typedef struct {
    u8 prefix[4];
    const RoadDotArtwork *art;
    u8 gap08[0x60 - 8];
    s16 travel_x[16], travel_y[16];
    u8 gapA0;
    u8 route[64];
    s8 road;
    u8 route_index, gapE3, step;
    u8 gapE5[0x108 - 0xe5];
    u32 tick;
    u8 gap10C[0x312 - 0x10c];
    u8 reveal_road, reverse;
    s8 phase;
    u8 opening, revealing;
} WorldMapContext;

extern WorldMapContext *world_map_context;
extern const Location world_locations[];
extern const u8 world_icon_phases[], world_node_states[];
extern u8 world_path_flags[5];
extern void world_load_texture(const void *, const void *, int, int, int);
extern void world_draw_dot(int, int, int);
extern const Road campaign_roads[];
extern const u32 campaign_display_offsets[];
extern const Point campaign_display_points[];
extern const u32 campaign_road_count;
extern const u8 campaign_road_flags[];
extern const u8 campaign_location_icons[];
extern const CampaignArtwork *campaign_artwork;
extern const Point campaign_waypoints[][14];
extern u32 campaign_travel_next;

/* A logical connection has at most two seven-bend sections. The native x/y
 * arrays have 16 slots including endpoints and a zero terminator. Page one
 * section at a time rather than overwriting the following world state. */
static void campaign_travel_page(WorldMapContext *ctx, int first) {
    s16 *xs = ctx->travel_x, *ys = ctx->travel_y;
    int signed_road = ctx->road, road = signed_road < 0 ? -signed_road : signed_road;
    int route = ctx->route_index, from, to;
    unsigned int cursor = first ? 0 : campaign_travel_next;
    int n, count = 1, bends = 0, more = 0;
    s16 x, y;
    if (road < 1 || road > (int)campaign_road_count || route > 62) {
        xs[0] = ys[0] = 0;
        campaign_travel_next = 14;
        return;
    }
    from = ctx->route[route];
    to = ctx->route[route + 1];
    if (from < 1 || from > 40 || to < 1 || to > 40) {
        xs[0] = ys[0] = 0;
        campaign_travel_next = 14;
        return;
    }
    if (first) {
        x = world_locations[from - 1].position.x;
        y = world_locations[from - 1].position.y;
    } else {
        n = ctx->step;
        if (n > 14)
            n = 0;
        x = xs[n];
        y = ys[n];
    }
    for (n = 0; n < 16; ++n)
        xs[n] = ys[n] = 0;
    xs[0] = x;
    ys[0] = y;
    /* The native state machine rebuilds a road whenever step == 0. A continued
     * section starts at slot 1 so it uses the existing-road path next tick. */
    if (!first) {
        xs[1] = x;
        ys[1] = y;
        count = 2;
    }
    while (cursor < 14 && bends < 7) {
        n = signed_road < 0 ? 13 - (int)cursor : (int)cursor;
        ++cursor;
        if (!campaign_waypoints[road - 1][n].x)
            continue;
        xs[count] = campaign_waypoints[road - 1][n].x;
        ys[count] = campaign_waypoints[road - 1][n].y;
        ++count;
        ++bends;
    }
    for (n = (int)cursor; n < 14; ++n) {
        int at = signed_road < 0 ? 13 - n : n;
        if (campaign_waypoints[road - 1][at].x)
            more = 1;
    }
    if (!more) {
        xs[count] = world_locations[to - 1].position.x;
        ys[count] = world_locations[to - 1].position.y;
        ++count;
        cursor = 14;
    }
    xs[count] = ys[count] = 0;
    campaign_travel_next = cursor;
    ctx->step = first ? 0 : 1;
}
void campaign_prepare_road(void) {
    WorldMapContext *ctx = world_map_context;
    campaign_travel_page(ctx, 1);
}
int campaign_more_road(void) {
    WorldMapContext *ctx = world_map_context;
    s16 *xs = ctx->travel_x;
    unsigned int current = ctx->step;
    if (current >= 15)
        return 0;
    if (xs[current + 1])
        return 1;
    if (campaign_travel_next >= 14)
        return 0;
    campaign_travel_page(ctx, 0);
    return xs[1] != 0;
}
int campaign_location_icon(int id) {
    if (id < 1 || id > 40)
        return 0;
    if (campaign_artwork) {
        return campaign_artwork->icons[campaign_artwork->index[id - 1]].castle;
    }
    return (campaign_location_icons[(id - 1) >> 3] >> ((id - 1) & 7)) & 1;
}
/* Only replace image selection. The original renderer still controls visibility,
 * clipping, location positions, mission badges and graphics state. */
void campaign_icon_texture(int index, int state) {
    const Icon *entry = &campaign_artwork->icons[campaign_artwork->index[index]];
    const WorldMapContext *ctx = world_map_context;
    unsigned int tick = ctx->tick, frame = 0;
    int height = 16;
    const IconFrame *art;
    if (!entry->castle) {
        if (state == 1)
            frame = (index + tick / 6) % 3;
        else {
            const u8 *phases = world_icon_phases;
            unsigned int phase = tick % 90;
            frame = phase < 4 ? phases[phase] : 0;
            height = 13;
        }
    }
    art = (state == 1 ? entry->active : entry->inactive) + frame;
    world_load_texture(art->palette, art->pixels, 16, height, 0);
}
static int node_state(int id) {
    const u8 *states = world_node_states;
    return id > 0 && id <= 40 ? (states[(id - 1) >> 2] >> (((id - 1) & 3) * 2)) & 3 : 0;
}
int campaign_road_open(int id) {
    const u8 *flags = world_path_flags;
    int flag;
    if (id < 1 || id > (int)campaign_road_count)
        return 0;
    if (!campaign_roads[id - 1].from || !campaign_roads[id - 1].to)
        return 0;
    flag = campaign_road_flags[id - 1];
    if (flag)
        return (flags[(flag - 1) >> 3] >> ((flag - 1) & 7)) & 1;
    return node_state(campaign_roads[id - 1].from) && node_state(campaign_roads[id - 1].to);
}
void campaign_set_road(int id, int open) {
    u8 *flags = world_path_flags;
    int flag, mask;
    if (id < 1 || id > (int)campaign_road_count)
        return;
    flag = campaign_road_flags[id - 1];
    if (flag < 1 || flag > 40)
        return;
    mask = 1 << ((flag - 1) & 7);
    flags[(flag - 1) >> 3] = (flags[(flag - 1) >> 3] & ~mask) | (open ? mask : 0);
}
int campaign_find_road(int from, int to) {
    int r;
    if (from < 1 || from > 40 || to < 1 || to > 40 || from == to)
        return 0;
    for (r = 0; r < (int)campaign_road_count; ++r) {
        if (campaign_roads[r].from == from && campaign_roads[r].to == to)
            return r + 1;
        if (campaign_roads[r].from == to && campaign_roads[r].to == from)
            return -r - 1;
    }
    return 0;
}
void campaign_find_path(int from, int to, u8 *out) {
    int distance[41], previous[41], seen[41], reverse[41];
    int i, current, r, next, cost, best, n;
    *out = 0;
    if (from < 1 || from > 40 || to < 1 || to > 40 || !node_state(from) || !node_state(to))
        return;
    if (from == to) {
        out[0] = (u8)from;
        out[1] = 0;
        return;
    }
    for (i = 0; i <= 40; ++i) {
        distance[i] = 255;
        previous[i] = 0;
        seen[i] = 0;
    }
    distance[from] = 1;
    for (;;) {
        current = 0;
        best = 255;
        for (i = 1; i <= 40; ++i)
            if (!seen[i] && distance[i] < best) {
                current = i;
                best = distance[i];
            }
        if (!current)
            break;
        seen[current] = 1;
        for (r = 0; r < (int)campaign_road_count; ++r) {
            next = campaign_roads[r].from == current ? campaign_roads[r].to
                   : campaign_roads[r].to == current ? campaign_roads[r].from
                                                     : 0;
            if (!next || !node_state(next) || !campaign_road_open(r + 1))
                continue;
            cost = ((current != from && current != to && node_state(current) == 2) ||
                    (next != from && next != to && node_state(next) == 2))
                       ? 40
                       : 1;
            if (distance[current] + cost < distance[next]) {
                distance[next] = distance[current] + cost;
                previous[next] = current;
            }
        }
    }
    if (distance[to] >= 255)
        return;
    n = 0;
    current = to;
    while (current && n < 41) {
        reverse[n++] = current;
        if (current == from)
            break;
        current = previous[current];
    }
    if (!current || n > 40)
        return;
    while (n)
        *out++ = (u8)reverse[--n];
    *out = 0;
}
void campaign_draw_roads(int x, int y) {
    const WorldMapContext *context = world_map_context;
    const RoadDotArtwork *art = context->art;
    int r, active, phase, reverse, opening;
    unsigned int n, begin, end, cut;
    active = context->revealing ? context->reveal_road : 0;
    phase = context->phase;
    if (phase < 0)
        phase = 0;
    if (phase > 6)
        phase = 6;
    reverse = context->reverse != 0;
    opening = context->opening != 0;
    world_load_texture(art->palette, art->pixels, 16, 6, 0);
    for (r = 0; r < (int)campaign_road_count; ++r) {
        if (!campaign_roads[r].from || !campaign_roads[r].to)
            continue;
        begin = campaign_display_offsets[r];
        end = campaign_display_offsets[r + 1];
        if (active == r + 1) {
            /* Native reveal ticks use seven phases. Apply those phases to the
             * full resampled shape, without indexing the old seven-dot table. */
            cut = begin + ((end - begin) * (unsigned int)(phase + 1) + 6) / 7;
            if (reverse && opening)
                cut = begin + ((end - begin) * (unsigned int)phase) / 7;
            if (opening != reverse)
                end = cut;
            else
                begin = cut;
        } else if (!campaign_road_open(r + 1))
            continue;
        for (n = begin; n < end; ++n)
            world_draw_dot(x + campaign_display_points[n].x, y + campaign_display_points[n].y, 5);
    }
}
