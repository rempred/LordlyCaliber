/*
 * World map routing, scripted path changes and command availability. The controller keeps
 * its route and pending animation in Loader79730State at D_80197AF8. LoaderRouteSearch
 * exists only while choosing a route.
 *
 * For a new connection, align the neighbor list D_801A6890, endpoint pairs D_801A6954,
 * visibility bits D_80196A81 and the point row in D_801A70B0. Edit the costs here to change
 * which route wins. The controller advances the calendar at segment boundaries along that
 * route. Map entry also prepares the army at the end of this file.
 */

#include "common/bcopy.h"
#include "common/types.h"
#include "game/army_records.h"
#include "game/character_record.h"
#include "game/cold_boot_loader_79730.h"
#include "game/cold_boot_loader_panels.h"
#include "game/member_sprite_count.h"
#include "game/panel_constructor.h"
#include "game/sound_channel_services.h"

typedef struct {
    s32 distance[64];
    s32 previous[64];
    s32 path[64];
    u8 cost[40][40];
    u8 visited[64];
} LoaderRouteSearch;

static const u8 s_route_lead[8] = { 0 };
static const u8 D_801A6890[31][5] = {
    { 2, 3, 0xFF, 0xFF, 0xFF }, { 3, 2, 4, 11, 0xFF }, { 4, 3, 6, 7, 0xFF },
    { 6, 4, 7, 9, 0xFF }, { 7, 4, 6, 8, 0xFF }, { 8, 12, 7, 9, 0xFF },
    { 9, 6, 8, 0xFF, 0xFF }, { 11, 3, 24, 0xFF, 0xFF }, { 12, 8, 16, 39, 0xFF },
    { 14, 16, 21, 0xFF, 0xFF }, { 16, 12, 14, 18, 33 }, { 17, 20, 21, 0xFF, 0xFF },
    { 18, 16, 20, 0xFF, 0xFF }, { 20, 17, 18, 21, 0xFF }, { 21, 14, 17, 20, 0xFF },
    { 22, 24, 25, 0xFF, 0xFF }, { 23, 24, 0xFF, 0xFF, 0xFF }, { 24, 11, 22, 23, 25 },
    { 25, 22, 24, 26, 28 }, { 26, 25, 27, 0xFF, 0xFF }, { 27, 26, 28, 34, 0xFF },
    { 28, 25, 27, 0xFF, 0xFF }, { 30, 31, 35, 0xFF, 0xFF }, { 31, 30, 35, 38, 0xFF },
    { 33, 16, 0xFF, 0xFF, 0xFF }, { 34, 27, 36, 0xFF, 0xFF }, { 35, 30, 31, 37, 36 },
    { 36, 34, 37, 35, 0xFF }, { 37, 35, 36, 39, 0xFF }, { 38, 31, 39, 0xFF, 0xFF },
    { 39, 12, 37, 38, 0xFF },
};
static const u8 s_route_padding[40] = { 0 };
static const u8 D_801A6954[40][2] = {
    { 2, 3 }, { 3, 4 }, { 3, 11 }, { 4, 7 }, { 6, 7 }, { 6, 9 },
    { 7, 8 }, { 8, 12 }, { 11, 24 }, { 12, 16 }, { 12, 39 }, { 14, 16 },
    { 14, 21 }, { 16, 18 }, { 16, 33 }, { 17, 20 }, { 17, 21 }, { 18, 20 },
    { 20, 21 }, { 22, 24 }, { 22, 25 }, { 23, 24 }, { 24, 25 }, { 25, 26 },
    { 25, 28 }, { 26, 27 }, { 27, 28 }, { 27, 34 }, { 30, 31 }, { 30, 35 },
    { 31, 35 }, { 31, 38 }, { 34, 36 }, { 35, 37 }, { 36, 37 }, { 37, 39 },
    { 38, 39 }, { 4, 6 }, { 35, 36 }, { 8, 9 },
};
const u16 D_801A69A4[12] = {
    0x01DE, 0x01DD, 0x01E0, 0x01DF,
    0x01DF, 0x01E0, 0x01DD, 0x01DE,
    0x01E0, 0x01DF, 0x01DE, 0x01DD,
};
const u16 D_801A69BC[] = { 0x0100, 0x0200, 0x0600 };
static const u8 s_speed_padding[12] = { 0 };

extern SoundChannel D_800EB240;
extern u8 D_80196A81[];
extern u8 D_80196A86[];
extern u8 D_80196A93[];
extern void *D_800C4BB8;
extern const double D_801A8190;
extern const double D_801A8198;
extern u8 D_80196A9A;

extern u16 g_player_soldier_hp_table[];
extern u8 D_80191010[];

void *resource_free(void *buffer);
void panel_init_text_content(Panel *panel, u32 key);
int __builtin_abs(int);
void *resource_alloc(u32 bytes);
s32 func_0004813C(s32 mask);
s32 event_flag_test(s16 flag);
void inventory_recount_equipped(void);

static int func_0007d960(int index);
int world_map_get_node_kind(int index);

/* Reflect the same source and destination offsets about both axes of a 320 pixel frame. */
#define BLEND_FOUR(dx, dy, sourceX, sourceY) { \
    s32 row = (dy) * 320; \
    s32 col = (dx); \
    s32 srcCol = (sourceX); \
    s32 srcRow = (sourceY) * 320; \
    world_map_blend_exit_pixel(center + col + row, center + srcCol + srcRow); \
    world_map_blend_exit_pixel(center + col - row, center + srcCol - srcRow); \
    world_map_blend_exit_pixel(center - col + row, center - srcCol + srcRow); \
    world_map_blend_exit_pixel(center - col - row, center - srcCol - srcRow); \
}

/* === Prompts and option help === */

/* Open the keyed confirmation of the given kind with final bounds (36,160) to (284,200). */
void world_map_open_confirmation_panel(s32 key, u16 kind)
{
    func_00054e24(key, kind, 0x98, 0xAC, 0xA8, 0xBC, 0x24, 0xA0, 0x11C, 0xC8);
}

/* Request sound 0x10 and show the help key in the wider 264 pixel panel. */
void world_map_open_help_panel(s32 key, u16 kind)
{
    func_0003fb94(&D_800EB240, 0x10);
    func_00054e24(key, kind, 0x98, 0xAC, 0xA8, 0xBC, 0x1C, 0xA0, 0x124, 0xC8);
}

/* Show a message of the given kind using the same bounds as the help panel. */
void world_map_open_wide_message_panel(s32 key, u16 kind)
{
    func_00054e24(key, kind, 0x98, 0xAC, 0xA8, 0xBC, 0x1C, 0xA0, 0x124, 0xC8);
}

/* Select sound 9 or 6 from bits 12 to 15 of the key, then open the wide panel for any key. */
void world_map_open_message_with_sound(s32 key, u16 kind)
{
    if ((key & 0xF000) == 0x6000) {
        func_0003fb94(&D_800EB240, 9);
    } else if ((key & 0xF000) == 0x7000) {
        func_0003fb94(&D_800EB240, 6);
    }
    func_00054e24(key, kind, 0x98, 0xAC, 0xA8, 0xBC, 0x1C, 0xA0, 0x124, 0xC8);
}

/* Create panel 5 on first use. Later keys replace its text while keeping the panel. */
void world_map_set_option_help(u32 key)
{
    Panel *panel;

    if (func_0005526c(5) == 0) {
        panel = func_00051eb0(5, 0, func_00052484, 0x98, 0xAA, 0xA8, 0xBA,
                              0x1C, 0x9E, 0x124, 0xC6);
    } else {
        panel = panel_find_by_id(5);
        resource_free(panel->content);
    }
    panel_init_text_content(panel, key);
}

/* === Route search and facing === */

/*
 * Write a zero terminated chain of physical node numbers, including start and end, or just
 * zero if unreachable. Supply distinct endpoints in the range 1 to 39. Reconstruction takes
 * at least one predecessor step. The caller supplies the route buffer.
 */
void world_map_find_weighted_route(u8 start, u8 end, u8 *route)
{
    LoaderRouteSearch search;
    u8 *out;
    s32 i, j, best_distance;
    u8 from, to;
    s32 current;

    /* 255 represents both a missing edge and an unreached node. */
    for (i = 0; i < 40; i++) {
        search.visited[i] = 0;
        search.distance[i] = 255;
        search.previous[i] = 255;
        for (j = 39; j >= 0; j--) {
            search.cost[i][j] = 255;
        }
    }
    /* Each of the 31 rows has a source and up to four neighbors. A 0xFF ends the row. */
    for (i = 0; i < 31; i++) {
        const u8 *row = D_801A6890[i];
        from = *row++;
        if ((u8)world_map_get_node_kind(from)) {
            for (j = 0; j < 4; j++) {
                to = *row++;
                if (to == 255) break;
                /*
                 * Both kinds must be nonzero. Each neighbor pair needs a path ID since the
                 * bit reader subtracts one.
                 */
                if ((u8)world_map_get_node_kind(to) &&
                    (u8)func_0007d960((u8)(world_map_find_signed_path(from, to) > 0 ?
                        world_map_find_signed_path(from, to) : -world_map_find_signed_path(from, to)))) {
                    /*
                     * Charge 40 in both directions for an edge touching a kind 2 transit
                     * node. Entering and leaving it can cost 80. The requested endpoints
                     * are exempt.
                     */
                    if (((u8)world_map_get_node_kind(to) == 2 && ((to != start) & (to != end))) ||
                        ((u8)world_map_get_node_kind(from) == 2 && ((from != start) & (from != end)))) {
                        search.cost[from][to] = 40;
                        search.cost[to][from] = 40;
                    } else {
                        search.cost[from][to] = 1;
                        search.cost[to][from] = 1;
                    }
                }
            }
        }
    }
    /* Starting at 1 leaves room for at most 253 edge cost units below the sentinel 255. */
    search.distance[start] = 1;
    current = start;
    do {
        i = current;
        search.visited[i] = 1;
        best_distance = 255;
        /* Scan in ascending order. Ties keep the first predecessor and first best index. */
        for (j = 1; j < 40; j++) {
            if (!search.visited[j]) {
                if (search.cost[i][j] < 255 &&
                    search.distance[i] + search.cost[i][j] < search.distance[j]) {
                    search.distance[j] = search.distance[i] + search.cost[i][j];
                    search.previous[j] = i;
                }
                if (search.distance[j] < best_distance) {
                    best_distance = search.distance[j];
                    current = j;
                }
            }
        }
    } while (best_distance < 255);
    out = route;
    i = 0;
    /* Follow predecessors from end to start, then emit them in travel order. */
    search.path[0] = end;
    if (search.distance[end] != 255) {
        do {
            i++;
            search.path[i] = search.previous[search.path[i - 1]];
        } while (search.path[i] != start);
        while (i >= 0) {
            *out++ = search.path[i--];
        }
    }
    *out = 0;
}

/*
 * Choose a facing from the reference point toward (x,y). Codes 0, 2, 4 and 6 face down,
 * right, up and left. Odd codes fill the diagonals. A zero displacement keeps the old
 * facing.
 */
void world_map_update_traveler_direction(s32 x, s32 y)
{
    Loader79730State *state = D_80197AF8;
    s32 dx = x - state->referenceX;
    s32 dy = y - state->referenceY;
    s32 width = __builtin_abs(dx);
    s32 height = __builtin_abs(dy);

    if ((dx == 0) & (dy != 0)) {
        state->direction = dy > 0 ? 0 : 4;
    } else if ((dy == 0) & (dx != 0)) {
        state->direction = dx > 0 ? 2 : 6;
    } else if (dy > 0) {
        /*
         * For mixed axes the vertical threshold uses integer division. Equality stays
         * diagonal.
         */
        if (width < height / 2) {
            state->direction = 0;
        } else {
            state->direction = dx > 0 ? 1 : 7;
        }
    } else if (dy < 0) {
        if (width < height / 2) {
            state->direction = 4;
        } else {
            state->direction = dx > 0 ? 3 : 5;
        }
    }
}

/* === Packed map state and script commands === */

/*
 * Set the enable bit used by route search and path drawing. Path numbers start at one.
 * Supply 0 or 1 since the shifted value is unmasked.
 */
void world_map_write_path_visibility(u8 number, u8 value)
{
    s32 index = number - 1;
    s32 bits = D_80196A81[index / 8];
    s32 shift = index & 7;
    s32 cleared = bits & ~(1 << shift);

    D_80196A81[index / 8] = cleared | (value << shift);
}

/* Return the path bit for the one based ID in the low byte of index. */
static int func_0007d960(int index)
{
    int bitIndex = (index & 0xFF) - 1;

    return (D_80196A81[bitIndex / 8] >> (bitIndex & 7)) & 1;
}

/*
 * Read a two bit node kind, four nodes per byte starting with the low pair. Zero excludes
 * the node from selection and route search.
 */
int world_map_get_node_kind(int index)
{
    int slot = (index & 0xFF) - 1;

    return (D_80196A86[slot / 4] >> ((slot & 3) * 2)) & 3;
}

/* Replace the selected pair of bits. Values wider than two bits can affect adjacent nodes. */
static inline void store_pair(u8 number, u8 value)
{
    s32 index = number - 1;
    s32 shift;
    u8 bits = D_80196A86[index / 4];
    shift = (index & 3) * 2;
    bits &= ~(3 << shift);
    D_80196A86[index / 4] = bits | (value << shift);
}

/* Set or clear the independent marker bit for a one based node number. */
static inline void store_bit(u8 number, u8 value)
{
    s32 cleared;
    s32 index = number - 1;
    cleared = D_80196A93[index / 8] & (~(1 << (index & 7)));
    D_80196A93[index / 8] = cleared | (value << ((number - 1) & 7));
}

/*
 * Consume one node and mode from D_80193A8C. Return 1 for a pending path animation, 0 for a
 * command without a path and negative one at the end of the stream. The controller commits
 * path visibility after stepping the animation.
 */
s8 world_map_read_path_command(void)
{
    u8 **stream = &D_80193A8C;
    u8 *cursor = *stream;
    Loader79730Path *path = &D_80197AF8->path;
    s8 first = *cursor;
    s8 result;
    result = 0;
    /* A leading 0xFF ends the stream. The four byte clear stops before path->active. */
    if ((u8)first == 0xFF) {
        *stream = 0;
        bzero(path, 4);
        result = -1;
    } else {
        s8 mode;
        s8 endpoint;
        cursor++;
        mode = *cursor++;
        endpoint = (s8)first;
        /* Modes 0 through 2 set kinds. The signed comparison also admits negative bytes. */
        if (mode < 3) {
            func_0003fb94(&D_800EB240, 0x2DB);
            store_pair(endpoint, mode);
        }
        /* Mode 5 removes a marker and 6 adds one. Neither writes the kind. */
        if (mode == 5 || mode == 6) {
            if (mode == 6) func_0003fb94(&D_800EB240, 0x2E3);
            store_bit(endpoint, mode != 5);
        }
        /* Consume a separator here, but leave a following node in place for the next call. */
        if (*cursor == 0xFF) {
            cursor++;
        } else if ((path->pair = world_map_find_signed_path(endpoint, *cursor)) != 0) {
            path->reverse = path->pair < 0;
            path->active = 0;
            /*
             * Reverse paths start at the last of seven point slots. Store the magnitude for
             * lookup.
             */
            path->step = path->reverse ? 6 : 0;
            path->pair = __builtin_abs(path->pair);
            /* Mode 4 hides only the connection. Either endpoint with mode 0 also hides it. */
            path->visible = mode != 0 && mode != 4 && cursor[1] != 0;
            result++;
        }
        D_80193A8C = cursor;
    }
    return result;
}

/* The initializer passes the selector high bit here. This entry has no side effects. */
void func_0007dc00(u32 highBit)
{
    (void)highBit;
}

/*
 * Return the first matching path ID, positive in table order and negative in reverse. Zero
 * means the pair is absent.
 */
s8 world_map_find_signed_path(u8 first, u8 second)
{
    s32 index;
    /* Keeping the first endpoint on a local base reproduces the two table cursors. */
    const u8 (*pairs)[2] = D_801A6954;

    for (index = 0; index < 40; index++) {
        if (first == pairs[index][0] && second == D_801A6954[index][1]) {
            return index + 1;
        }
        if (first == D_801A6954[index][1] && second == pairs[index][0]) {
            return -(index + 1);
        }
    }
    return 0;
}

/* === Exit frame and radial blend === */

/* Allocate and return a snapshot of 320 by 240 halfwords for the exit transition. */
void *world_map_copy_exit_frame(void)
{
    void *copy = resource_alloc(0x25800);

    bcopy(D_800C4BB8, copy, 0x25800);
    return copy;
}

/* Blend RGB555 channels into dst with the two table weights and force bit zero on. */
void world_map_blend_exit_pixel(u16 *dst, const u16 *src)
{
    float red, green, blue;
    u16 r, g, b;

    red = (float)((*dst >> 11) & 31);
    green = (float)((*dst >> 6) & 31);
    blue = (float)((*dst >> 1) & 31);

    red = red * D_801A8190 + (float)((*src >> 11) & 31) * D_801A8198;
    green = green * D_801A8190 + (float)((*src >> 6) & 31) * D_801A8198;
    blue = blue * D_801A8190 + (float)((*src >> 1) & 31) * D_801A8198;

    r = (u32)red;
    g = (u32)green;
    b = (u32)blue;
    *dst = ((r & 31) << 11) | ((g & 31) << 6) | ((b & 31) << 1) | 1;
}

/*
 * Blend the captured frame in place around the supplied center. At scale s, radii run from
 * 2*s + 1 through 8*s + 2. The bounds assume the screen center (160,120).
 */
void world_map_blend_exit_rings(s16 center_x, s16 center_y)
{
    u16 *center;
    s16 source_x, source_y, x, y, error;
    s32 radius, limit;
    s16 scale = D_80197AF8->radiusScale;
    center = (u16 *)D_80197AF8->buffer3C + center_x + center_y * 320;
    for (radius = scale * 2 + 1, limit = scale * 8 + 3; radius < limit; radius++) {
        x = radius;
        y = 0;
        error = x;
        while (x >= y) {
            s32 wide_x = (s16)x;
            s16 wide_y = y;
            source_x = x + 1;
            if (wide_y == 0 || wide_y * 2 < wide_x) source_y = y;
            else source_y = y + 1;
            /* Reflect one octant, then exchange axes to cover the other four octants. */
            if ((source_x < 160) & (source_y < 120)) {
                BLEND_FOUR(x, y, source_x, source_y);
            }
            if ((source_y < 160) & (source_x < 120)) {
                BLEND_FOUR(y, x, source_y, source_x);
            }
            error = (error + 1) - ((u32)y++ << 1);
            if (error < 0) {
                error += ((u32)(x-- - 1) << 1);
            }
        }
    }
}

/* === Command strip and army preparation === */

/*
 * Rebuild the command IDs in display order. Retain the selected ID if it still appears
 * after the availability checks. The strip renderer uses count to skip the 0xFF padding.
 */
void world_map_build_command_list(void)
{
    s32 i;
    u8 selected = D_80197AF8->choices[D_80197AF8->selection];
    /* Retail keeps this disabled choice in a saved register. */
    s32 include_seven = 0;

    for (i = 0; i < 7; i++) D_80197AF8->choices[i] = 0xFF;
    i = 0;
    D_80197AF8->choices[i++] = 0;
    D_80197AF8->choices[i++] = 3;
    /*
     * Command 6 depends on request 0x80. Command 2 requires both flag 1 and a nonzero first
     * entry for the current region.
     */
    if (func_0004813C(0x80)) D_80197AF8->choices[i++] = 6;
    if (event_flag_test(1) && D_801A7AE0[(D_80196A9A & 63) - 1][0].value)
        D_80197AF8->choices[i++] = 2;
    if (include_seven) D_80197AF8->choices[i++] = 7;
    /* Options and the two slot save menu always close the list. */
    D_80197AF8->choices[i++] = 1;
    D_80197AF8->choices[i++] = 4;
    D_80197AF8->count = i;

    if (selected != D_80197AF8->choices[D_80197AF8->selection]) {
        for (i = 0; i < 7; i++) {
            if (D_80197AF8->choices[i] == selected) {
                D_80197AF8->selection = i;
                break;
            }
        }
    }
}

/*
 * Map soldier ranks 0, 1 and 2 to multiples of the truncated third. Rank 3 receives max HP
 * including any remainder.
 */
static inline s16 scaled_hp(s32 rank, s16 third, CharacterRecord *base)
{
    if (rank < 3) {
        /* The retail zero path tests the low byte before the widened value. */
        if ((u8)rank == 0) {
            if (rank) return base->max_hp;
            return (u16)rank;
        }
        return third * rank;
    }
    return base->max_hp;
}

/*
 * Prepare the player army on map entry. Retain only the low legion bit and two low squad
 * bits, normalize occupied character rows, rescale soldier HP and recount equipment.
 * Character healing and soldier scaling use separate rules.
 */
void func_0007e2e4(void)
{
    s32 i, level_sum, character_count;
    s16 third;
    CharacterRecord *base;
    s32 slot;
    u16 *hp;
    LegionRecord *legion;
    SquadRecord *squad;
    for (i = 0, legion = g_legion_records; i < 10; i++, legion++) {
        ((volatile LegionRecord *)legion)->flags &= 1;
    }
    for (i = 0, squad = g_squad_records; i < SQUAD_RECORD_COUNT; i++, squad++) {
        ((volatile SquadRecord *)squad)->flags &= 3;
    }
    level_sum = 0;
    i = 1;
    character_count = 0;
    for (; i < PLAYER_CHARACTER_TABLE_COUNT; i++) {
        CharacterRecord *row = &g_player_character_records[i].record;
        if (row->primary_class_id) {
            /* For primary class 44 replace both class fields, even if they differed. */
            if (row->primary_class_id == 44)
                row->secondary_class_id = row->primary_class_id = 43;
            /*
             * Only living characters refill. All occupied rows lose fatigue and contribute
             * to the average, including rows at zero HP.
             */
            if (row->hp) row->hp = row->max_hp;
            row->fatigue = 0;
            row->status_flags &= CHARACTER_STATUS_SQUAD_LEADER;
            level_sum += row->level;
            character_count++;
        }
    }
    /* Pass the truncated average to the row zero update, or zero for an empty roster. */
    if (character_count) level_sum /= character_count;
    base = &g_player_character_records[0].record;
    character_init_stats_to_level(base, (u8)level_sum);
    third = (u32)g_player_character_records[0].record.hp / 3;
    i = 0;
    /* The 120 soldier entries begin at index 100. Read each rank before replacing its HP. */
    hp = &g_player_soldier_hp_table[PLAYER_CHARACTER_TABLE_COUNT];
    slot = PLAYER_CHARACTER_TABLE_COUNT;
    do {
        s32 rank = (u8)func_00040FF4(0, slot);
        *hp = scaled_hp(rank, third, base);
        hp++;
        D_80191010[slot] = 0;
        slot++;
        i++;
    } while (i < 120);
    /* Keep the old maximum available throughout the rank loop, then publish the new one. */
    g_player_soldier_hp_table[99] = base->max_hp;
    inventory_recount_equipped();
}
