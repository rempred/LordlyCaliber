/*
 * ESET orders and automatic supplies for stage map units. MapUnit holds the current
 * node at +0xBA and the supply selector at +0xBB. Section 2 supplies actions and
 * transitions in 18 byte rows. Section 3 supplies conditions in 10 byte rows.
 * func_00121DA8 applies an order and eset_resolve_section2_gate chooses a possible next
 * code.
 *
 * To change routes, check both the direct waypoint setters and the wake_publish helpers
 * used by ESET. To change when orders advance, check which conditions read D_801F0EBA
 * and which change the unit on evaluation. The final three functions consume squad
 * items. Site diversions are handled in squad_supply_end.c.
 */

#include "common/syncprintf.h"
#include "common/types.h"
#include "game/army_records.h"
#include "game/map_unit.h"
#include "game/ovl03_terrain_height.h"
#include "game/stage_map_site.h"
#include "game/unit_cleanup.h"
#include "game/unit_record_lookup.h"

typedef float f32;

/*
 * RuntimeUnit and MapUnit view the same storage here. The route uses a count at +0x20
 * and a one based cursor at +0x24. The explicit and acquired unit indices at +0x80 and
 * +0x84 use -1 for none. Bytes +0x91 and +0x92 select route and idle behavior
 * separately.
 */
typedef struct RuntimeUnit {
    u32 unk_00;
    u32 unk_04;
    f32 unk_08, unk_0C, unk_10;
    s32 unk_14;
    f32 unk_18, unk_1C;
    u8 unk_20;
    u8 pad_21[3];
    s32 unk_24;
    u8 pad_28[0x24];
    f32 unk_4C, unk_50, unk_54;
    u8 pad_58[0xC];
    s32 unk_64;
    u8 pad_68[0x18];
    s32 unk_80, unk_84;
    u8 pad_88[9];
    u8 unk_91, unk_92;
} RuntimeUnit;

typedef struct { u8 bytes[18]; } WakeRecord18;

typedef double f64;

/* The four bounds in address order are minimum X, minimum Z, maximum X and maximum Z. */
/* Four contiguous float operands form a typed view of the existing data.
   The member accesses reproduce this compiler's per-point alias/reload behavior;
   this does not establish the original source declaration. */
typedef struct WakeBounds {
    f32 field_00;
    f32 field_04;
    f32 field_08;
    f32 field_0C;
} WakeBounds;

/* Numeric offsets and the 12-byte point stride are observed in this owner. */
typedef struct WakePoint { f32 x, y, z; } WakePoint;

/*
 * Three XYZ triples start at +0x28. The parallel cell array starts at +0x58. The backup
 * fields overlap MapUnit.dest_pos and home_tile.
 */
typedef struct WakeOwnerView {
    u8 bytes_00[0x20];
    u8 count;
    u8 bytes_21[7];
    WakePoint points[3];
    f32 backup_x, backup_y, backup_z;
    s32 cells[3];
    s32 backup_cell;
} WakeOwnerView;

extern f32 D_801F0D9C[];
/* Reload the upper bounds for every point in a multi-point update. */
extern volatile f32 D_801F0DA0;
extern volatile f32 D_801F0DA4;
extern u8 D_801971F1[][25];
extern WakeRecord18 D_801F0E76[];
extern WakeBounds D_801F0D98;
extern u8 D_800E7AB9;

static const f64 D_801EE610;
static const f64 D_801EE618;
static const f64 D_801EE620;
static const f64 D_801EE628;
static const f64 D_801EE630;

/*
 * Section 3 starts at D_801F0E19. These views select the kind, four rectangle bounds
 * and first parameter, respectively, in each row.
 */
extern u8 D_801F0E1A[][10];
extern u8 D_801F0E1B[][10];
extern u8 D_801F0E1C[][10];
extern u8 D_801F0E1D[][10];
extern u8 D_801F0E1E[][10];
extern u8 D_801F0E1F[][10];
/*
 * Five member IDs begin at squad offset 2. The next four views read scenario character
 * HP, maximum HP, status and fatigue using a 52 byte stride.
 */
extern u8 D_801971F2[][25];
extern u16 D_80195578[][26];
extern u16 D_80195576[][26];
extern u8 D_80195593[][52];
extern u8 D_80195592[][52];
extern u16 g_stage_clock_hour;
extern u16 D_801F0EBA;
/* The stage scan counts active nonplayer units with squad indices at least 30 here. */
extern u8 D_801F0FDE;
/*
 * For code 4, the first two views at index zero give node bytes 1 and 17. The third
 * view indexed by the code itself starts at byte 10.
 */
extern u8 D_801F0EBF[][18];
extern u8 D_801F0ECF[][18];
extern u8 D_801F0E80[][18];
extern u8 D_8018F481;
extern u16 D_801951F0;
extern u16 D_80195214;
extern u16 D_80195238;
extern u16 D_801952A4;
extern char D_801EE638[];
extern u16 D_8019532C[];

extern void map_unit_set_squad_deployed_flag(const void *unit);
extern void D_801B2B78(void *unit);
extern void func_0005c090(s32 index, s32 value);
extern s32 func_0005c110(s32 index);
extern u32 stage_map_calc_squad_item_capacity(s32 source_word);
extern void stage_squad_compact_items(void *record);
extern void stage_map_clear_all_unit_paths(void);
extern void func_00147FB8(int unused_first, int source_word);
extern void func_0015DF10(u32 value);

static void eset_apply_section2_node(RuntimeUnit *unit, WakeRecord18 *record);

/* === Placement and ordinary routes === */

/*
 * Place unit at world coordinates (x, y, z), mark its squad deployed and reset the
 * modes, targets and waypoint counters. A nonzero has_destination sets the retention
 * flag. Passing zero leaves any old value of that bit alone.
 */
void func_00120BC0(RuntimeUnit *unit, f32 x, f32 y, f32 z, s32 has_destination)
{
    unit->unk_0C = y;
    unit->unk_08 = x;
    unit->unk_10 = z;
    /*
     * For each axis take (coordinate minus minimum) times 64 divided by the span.
     * Truncate separately, then use row times 64 plus column without clipping.
     */
    /* Reuse the float arguments so KMC preserves the native calculation order. */
    z -= D_801F0D9C[0];
    z *= 64.0f;
    z /= D_801F0DA4 - D_801F0D9C[0];
    x -= D_801F0D98.field_00;
    x *= 64.0f;
    x /= D_801F0DA0 - D_801F0D98.field_00;
    unit->unk_14 = ((s32)z << 6) + (s32)x;
    /*
     * The initial destination and home cell match the spawn point. Facing and desired
     * facing start at three quarters of a turn.
     */
    unit->unk_4C = unit->unk_08;
    unit->unk_50 = unit->unk_0C;
    unit->unk_54 = unit->unk_10;
    unit->unk_64 = unit->unk_14;
    unit->unk_18 = 0.75f;
    unit->unk_1C = 0.75f;
    unit->unk_00 |= 1;
    map_unit_set_squad_deployed_flag(unit);
    unit->unk_84 = -1;
    unit->unk_80 = -1;
    unit->unk_91 = 0;
    unit->unk_92 = 0;
    unit->unk_20 = 0;
    unit->unk_24 = 0;
    unit->unk_00 &= ~4;
    unit->unk_00 &= ~0x200;
    if (has_destination) {
        /* The final conditional flag update reloads the word in retail. */
        ((volatile RuntimeUnit *)unit)->unk_00 |= MAP_UNIT_FLAG_HAS_DEST;
    }
}

/*
 * Replace runtime's path with one XYZ waypoint in ordinary mode. The route setters
 * clear both target indices, idle mode and destination retention before the unit
 * follows the new points.
 */
void map_unit_set_single_waypoint(RuntimeUnit *runtime, f32 x, f32 y, f32 z)
{
    MapUnit *unit = (MapUnit *)runtime;
    u32 flags;

    func_001072B8(unit);
    flags = unit->flags;
    unit->words_7c[2] = -1;
    unit->words_7c[1] = -1;
    unit->bytes_90[1] = 0;
    unit->words_7c[3] = 0;
    unit->bytes_90[2] = 0;
    unit->waypoint_pos[0] = x;
    unit->waypoint_pos[1] = y;
    unit->waypoint_pos[2] = z;
    unit->flags = flags & ~2;
    /* Destructive float updates retain the original saved-register lifetimes. */
    z -= D_801F0D9C[0];
    z *= 64.0f;
    z /= D_801F0DA4 - D_801F0D9C[0];
    x -= D_801F0D98.field_00;
    x *= 64.0f;
    x /= D_801F0DA0 - D_801F0D98.field_00;
    /*
     * A count of one starts on the final point. Bit 0x02 enables route processing, with
     * explicit tracking bits 0x04 and 0x200 clear.
     */
    unit->field_20 = 1;
    unit->word_24 = 1;
    unit->flags &= ~4;
    unit->flags &= ~0x200;
    unit->flags |= 2;
    unit->flags &= ~MAP_UNIT_FLAG_HAS_DEST;
    unit->words_58[0] = ((s32)z << 6) + (s32)x;
}

/* Convert world XZ to a linear cell, reloading the Z origin for each call. */
static inline s32 grid_cell_reload_z(f32 x, f32 z) {
    f32 z0 = *(volatile f32 *)D_801F0D9C;
    f32 x0;
    z -= z0;
    z *= 64.0f;
    z /= D_801F0DA4 - z0;
    x0 = D_801F0D98.field_00;
    x -= x0;
    x *= 64.0f;
    x /= D_801F0DA0 - x0;
    return ((s32)z << 6) + (s32)x;
}

/* Start an ordinary route for the unit at data using both XYZ triples in order. */
void map_unit_set_two_waypoints(u8 *data, f32 x, f32 y, f32 z, f32 x2, f32 y2, f32 z2) {
    MapUnit *unit = (MapUnit *)data;
    s32 cell;
    
    D_801B2B78(data);
    unit->words_7c[2] = -1;
    unit->words_7c[1] = -1;
    unit->bytes_90[1] = 0;
    unit->words_7c[3] = 0;
    unit->bytes_90[2] = 0;
    unit->waypoint_pos[0] = x;
    unit->waypoint_pos[1] = y;
    unit->waypoint_pos[2] = z;
    unit->flags &= ~2;
    cell = grid_cell_reload_z(x, z);
    /*
     * The second triple follows waypoint_pos in floats_34. Its cell goes in
     * words_58[1].
     */
    unit->floats_34[0] = x2;
    unit->floats_34[1] = y2;
    unit->floats_34[2] = z2;
    unit->words_58[0] = cell;
    cell = grid_cell_reload_z(x2, z2);
    unit->field_20 = 2;
    unit->word_24 = 1;
    unit->flags &= ~4;
    unit->flags &= ~0x200;
    unit->flags |= 2;
    unit->flags &= ~MAP_UNIT_FLAG_HAS_DEST;
    unit->words_58[1] = cell;
}

/*
 * Store all three XYZ triples and their cells on the unit at data. Begin at point one
 * with route and idle modes both zero.
 */
void func_00120FC4(u8 *data, f32 x, f32 y, f32 z, f32 x2, f32 y2, f32 z2, f32 x3, f32 y3, f32 z3) {
    MapUnit *unit = (MapUnit *)data;
    s32 cell;
    
    D_801B2B78(data);
    unit->words_7c[2] = -1;
    unit->words_7c[1] = -1;
    unit->bytes_90[1] = 0;
    unit->words_7c[3] = 0;
    unit->bytes_90[2] = 0;
    unit->waypoint_pos[0] = x;
    unit->waypoint_pos[1] = y;
    unit->waypoint_pos[2] = z;
    unit->flags &= ~2;
    cell = grid_cell_reload_z(x, z);
    unit->floats_34[0] = x2;
    unit->floats_34[1] = y2;
    unit->floats_34[2] = z2;
    unit->words_58[0] = cell;
    cell = grid_cell_reload_z(x2, z2);
    /* The third point occupies +0x40 through +0x4B, immediately before dest_pos. */
    unit->floats_34[3] = x3;
    unit->floats_34[4] = y3;
    unit->floats_34[5] = z3;
    unit->words_58[1] = cell;
    cell = grid_cell_reload_z(x3, z3);
    unit->field_20 = 3;
    unit->word_24 = 1;
    unit->words_58[2] = cell;
    unit->flags &= ~4;
    unit->flags &= ~0x200;
    unit->flags |= 2;
    unit->flags &= ~MAP_UNIT_FLAG_HAS_DEST;
}

/* === Pursuit routes === */

/*
 * Give the unit at data one waypoint and enable route pursuit. Leave +0x84 empty for
 * the next acquisition pass.
 */
void map_unit_set_single_pursuit_waypoint(u8 *data, f32 x, f32 y, f32 z) {
    MapUnit *unit = (MapUnit *)data;
    
    D_801B2B78(data);
    unit->bytes_90[1] = 0;
    *(s32 *)(data + 0x84) = -1;
    unit->words_7c[1] = -1;
    unit->words_7c[3] = 0;
    unit->bytes_90[2] = 0;
    unit->waypoint_pos[0] = x;
    unit->waypoint_pos[1] = y;
    unit->waypoint_pos[2] = z;
    *(u32 *)data &= ~2;
    z -= D_801F0D9C[0];
    z *= 64.0f;
    z /= D_801F0DA4 - D_801F0D9C[0];
    x -= D_801F0D98.field_00;
    x *= 64.0f;
    x /= D_801F0DA0 - D_801F0D98.field_00;
    unit->field_20 = 1;
    unit->word_24 = 1;
    *(u32 *)data &= ~4;
    *(u32 *)data &= ~0x200;
    *(u32 *)data |= 2;
    *(u32 *)data &= ~MAP_UNIT_FLAG_HAS_DEST;
    /*
     * Mode 1 allows a listed target to supply the destination without overwriting the
     * route waypoint.
     */
    unit->bytes_90[1] = 1;
    *(s32 *)(data + 0x84) = -1;
    unit->words_58[0] = ((s32)z << 6) + (s32)x;
}

/* Return the same 64 column cell number using the ordinary Z origin read. */
static inline s32 grid_cell(f32 x, f32 z) {
    f32 z0 = D_801F0D9C[0];
    f32 x0;
    z -= z0;
    z *= 64.0f;
    z /= D_801F0DA4 - z0;
    x0 = D_801F0D98.field_00;
    x -= x0;
    x *= 64.0f;
    x /= D_801F0DA0 - x0;
    return ((s32)z << 6) + (s32)x;
}

/*
 * Start a pursuit route on data with two XYZ points. The first point bounds the initial
 * search by its squared XZ distance from the unit.
 */
void map_unit_set_two_pursuit_waypoints(u8 *data, f32 x, f32 y, f32 z, f32 x2, f32 y2, f32 z2) {
    MapUnit *unit = (MapUnit *)data;
    s32 cell;
    
    D_801B2B78(data);
    unit->bytes_90[1] = 0;
    *(s32 *)(data + 0x84) = -1;
    unit->words_7c[1] = -1;
    unit->words_7c[3] = 0;
    unit->bytes_90[2] = 0;
    unit->waypoint_pos[0] = x;
    unit->waypoint_pos[1] = y;
    unit->waypoint_pos[2] = z;
    unit->flags &= ~2;
    cell = grid_cell(x, z);
    unit->floats_34[0] = x2;
    unit->floats_34[1] = y2;
    unit->floats_34[2] = z2;
    unit->words_58[0] = cell;
    cell = grid_cell(x2, z2);
    unit->field_20 = 2;
    unit->word_24 = 1;
    unit->flags &= ~4;
    unit->flags &= ~0x200;
    unit->flags |= 2;
    unit->flags &= ~MAP_UNIT_FLAG_HAS_DEST;
    unit->bytes_90[1] = 1;
    *(s32 *)(data + 0x84) = -1;
    unit->words_58[1] = cell;
}

/*
 * Start a pursuit route on data through three XYZ points. The search uses the current
 * waypoint distance until the cursor reaches point three.
 */
void map_unit_set_three_pursuit_waypoints(u8 *data, f32 x, f32 y, f32 z, f32 x2, f32 y2, f32 z2, f32 x3, f32 y3, f32 z3) {
    MapUnit *unit = (MapUnit *)data;
    s32 cell;
    
    D_801B2B78(data);
    unit->bytes_90[1] = 0;
    unit->words_7c[2] = -1;
    unit->words_7c[1] = -1;
    unit->words_7c[3] = 0;
    unit->bytes_90[2] = 0;
    unit->waypoint_pos[0] = x;
    unit->waypoint_pos[1] = y;
    unit->waypoint_pos[2] = z;
    unit->flags &= ~2;
    cell = grid_cell(x, z);
    unit->floats_34[0] = x2;
    unit->floats_34[1] = y2;
    unit->floats_34[2] = z2;
    unit->words_58[0] = cell;
    cell = grid_cell(x2, z2);
    unit->floats_34[3] = x3;
    unit->floats_34[4] = y3;
    unit->floats_34[5] = z3;
    unit->words_58[1] = cell;
    cell = grid_cell(x3, z3);
    unit->field_20 = 3;
    unit->word_24 = 1;
    unit->words_58[2] = cell;
    unit->flags &= ~4;
    unit->flags &= ~0x200;
    unit->flags |= 2;
    unit->flags &= ~MAP_UNIT_FLAG_HAS_DEST;
    unit->bytes_90[1] = 1;
    unit->words_7c[2] = -1;
}

/* === Avoidance routes === */

/*
 * Route unit to (x, y, z) in avoidance mode. The path search can mask cells around
 * nearby units. This setter clears both tracking indices.
 */
void map_unit_set_single_avoidance_waypoint(RuntimeUnit *unit, f32 x, f32 y, f32 z)
{
    MapUnit *map_unit = (MapUnit *)unit;
    u32 flags;

    func_001072B8(unit);
    flags = map_unit->flags;
    map_unit->bytes_90[1] = 0;
    *(s32 *)&map_unit->words_7c[2] = -1;
    map_unit->words_7c[1] = -1;
    map_unit->words_7c[3] = 0;
    map_unit->bytes_90[2] = 0;
    map_unit->waypoint_pos[0] = x;
    map_unit->waypoint_pos[1] = y;
    map_unit->waypoint_pos[2] = z;
    map_unit->flags = flags & ~2;
    /* Destructive float updates retain the original saved-register lifetimes. */
    z -= D_801F0D9C[0];
    z *= 64.0f;
    z /= D_801F0DA4 - D_801F0D9C[0];
    x -= D_801F0D98.field_00;
    x *= 64.0f;
    x /= D_801F0DA0 - D_801F0D98.field_00;
    map_unit->field_20 = 1;
    map_unit->word_24 = 1;
    /*
     * Route mode 2 starts the signed path counter at 90.
     * map_unit_reset_expired_avoidance_path discards the old path only once the counter
     * is negative.
     */
    map_unit->bytes_90[1] = 2;
    map_unit->words_7c[3] = 90;
    map_unit->flags &= ~4;
    map_unit->flags &= ~0x200;
    map_unit->flags |= 2;
    map_unit->flags &= ~MAP_UNIT_FLAG_HAS_DEST;
    *(s32 *)&map_unit->words_7c[2] = -1;
    map_unit->words_58[0] = ((s32)z << 6) + (s32)x;
}

/*
 * Set two ordered XYZ points on data, start at the first and initialize avoidance with
 * a fresh counter of 90.
 */
void map_unit_set_two_avoidance_waypoints(u8 *data, f32 x, f32 y, f32 z, f32 x2, f32 y2, f32 z2) {
    MapUnit *unit = (MapUnit *)data;
    s32 cell;
    
    D_801B2B78(data);
    unit->bytes_90[1] = 0;
    *(s32 *)(data + 0x84) = -1;
    unit->words_7c[1] = -1;
    unit->words_7c[3] = 0;
    unit->bytes_90[2] = 0;
    unit->waypoint_pos[0] = x;
    unit->waypoint_pos[1] = y;
    unit->waypoint_pos[2] = z;
    *(u32 *)data &= ~2;
    cell = grid_cell(x, z);
    unit->floats_34[0] = x2;
    unit->floats_34[1] = y2;
    unit->floats_34[2] = z2;
    unit->words_58[0] = cell;
    cell = grid_cell(x2, z2);
    unit->field_20 = 2;
    unit->word_24 = 1;
    *(u32 *)data &= ~4;
    *(u32 *)data &= ~0x200;
    *(u32 *)data |= 2;
    *(u32 *)data &= ~MAP_UNIT_FLAG_HAS_DEST;
    unit->bytes_90[1] = 2;
    *(s32 *)(data + 0x84) = -1;
    unit->words_7c[3] = 90;
    unit->words_58[1] = cell;
}

/*
 * Set all three avoidance waypoints on data. Each point has a separate cell, while the
 * route shares one counter at +0x88.
 */
void map_unit_set_three_avoidance_waypoints(u8 *data, f32 x, f32 y, f32 z, f32 x2, f32 y2, f32 z2, f32 x3, f32 y3, f32 z3) {
    MapUnit *unit = (MapUnit *)data;
    s32 cell;
    
    D_801B2B78(data);
    unit->bytes_90[1] = 0;
    unit->words_7c[2] = -1;
    unit->words_7c[1] = -1;
    unit->words_7c[3] = 0;
    unit->bytes_90[2] = 0;
    unit->waypoint_pos[0] = x;
    unit->waypoint_pos[1] = y;
    unit->waypoint_pos[2] = z;
    unit->flags &= ~2;
    cell = grid_cell(x, z);
    unit->floats_34[0] = x2;
    unit->floats_34[1] = y2;
    unit->floats_34[2] = z2;
    unit->words_58[0] = cell;
    cell = grid_cell(x2, z2);
    unit->floats_34[3] = x3;
    unit->floats_34[4] = y3;
    unit->floats_34[5] = z3;
    unit->words_58[1] = cell;
    cell = grid_cell(x3, z3);
    unit->field_20 = 3;
    unit->word_24 = 1;
    unit->words_58[2] = cell;
    unit->flags &= ~4;
    unit->flags &= ~0x200;
    unit->flags |= 2;
    unit->flags &= ~MAP_UNIT_FLAG_HAS_DEST;
    unit->bytes_90[1] = 2;
    unit->words_7c[2] = -1;
    unit->words_7c[3] = 90;
}

/* === Facing and idle orders === */

/*
 * Request angle in turns on the unit at data. Clear both modes and the acquired target
 * and set bit 0x02. This setter leaves the waypoint count untouched. With a zero count
 * the route handler turns in place.
 */
void map_unit_set_target_angle(u8 *data, f32 angle) {
    MapUnit *unit = (MapUnit *)data;
    
    D_801B2B78(data);
    unit->flags &= ~2;
    unit->bytes_90[1] = 0;
    unit->words_7c[3] = 0;
    unit->bytes_90[2] = 0;
    unit->target_angle = angle;
    unit->words_7c[2] = -1;
    unit->flags |= 2;
}

/*
 * Enable idle pursuit on data. Clear route processing and destination retention. A
 * saved angle of -1.0f lets the dispatcher start a new pursuit.
 */
void map_unit_set_idle_pursuit(u8 *data) {
    MapUnit *unit = (MapUnit *)data;
    
    D_801B2B78(data);
    unit->flags &= ~2;
    unit->bytes_90[1] = 0;
    unit->words_7c[3] = 0;
    unit->words_7c[2] = -1;
    unit->bytes_90[2] = 1;
    unit->float_9c = -1.0f;
    unit->flags &= ~MAP_UNIT_FLAG_HAS_DEST;
}

/*
 * Enable idle avoidance on data and clear the old pursuit index. This direct order
 * stores 2 in the idle byte. Section 2 interprets an idle command of 2 as destination
 * retention instead.
 */
void map_unit_set_idle_avoidance(u8 *data) {
    MapUnit *unit = (MapUnit *)data;
    
    D_801B2B78(data);
    unit->flags &= ~2;
    unit->bytes_90[1] = 0;
    unit->words_7c[3] = 0;
    /* Both writes address the same counter at +0x88. */
    *(f32 *)&unit->words_7c[3] = 0.0f;
    unit->words_7c[2] = -1;
    unit->bytes_90[2] = 2;
    unit->float_9c = -1.0f;
    unit->flags &= ~MAP_UNIT_FLAG_HAS_DEST;
}

/* === Waking a unit === */

/*
 * For a wakeable unit, activate it, set squad deployment and clear the previous route.
 * Apply the current node directly. The gate resolver and its population checks run
 * separately.
 */
void func_00121DA8(RuntimeUnit *unit)
{
    u32 flags = ((MapUnit *)unit)->flags;
    s32 state;
    u32 reset_flags;
    u32 stop_flags;
    f32 x, y, z;
    s32 cell;

    if (flags & 0x10) {
        ((MapUnit *)unit)->flags = flags | 1;
        /* Squad flags sit at +1 in each 25 byte record. Bit 0x04 records deployment. */
        D_801971F1[((MapUnit *)unit)->squad_index][0] |= 4;
        func_0010746C(unit);
        reset_flags = ((MapUnit *)unit)->flags;
        x = ((MapUnit *)unit)->pos[0];
        y = ((MapUnit *)unit)->pos[1];
        z = ((MapUnit *)unit)->pos[2];
        cell = ((MapUnit *)unit)->map_cell;
        state = ((MapUnit *)unit)->eset_node_id;
        ((MapUnit *)unit)->words_7c[3] = 0;
        ((MapUnit *)unit)->bytes_90[2] = 0;
        ((MapUnit *)unit)->bytes_90[1] = 0;
        ((MapUnit *)unit)->words_7c[1] = -1;
        *(s32 *)&((MapUnit *)unit)->words_7c[2] = -1;
        /*
         * End any temporary idle response and snapshot the current position as the new
         * destination before interpreting the node.
         */
        reset_flags &= ~MAP_UNIT_FLAG_HAS_DEST;
        reset_flags &= ~0x2000;
        ((MapUnit *)unit)->flags = reset_flags;
        ((MapUnit *)unit)->dest_pos[0] = x;
        ((MapUnit *)unit)->dest_pos[1] = y;
        ((MapUnit *)unit)->dest_pos[2] = z;
        ((MapUnit *)unit)->home_tile = cell;
        /*
         * Codes 0 and 1 leave the reset state intact. Code 2 retains this location and
         * code 3 starts idle pursuit.
         */
        switch (state) {
        case 0:
            break;
        case 1:
            break;
        case 2:
            ((MapUnit *)unit)->flags |= MAP_UNIT_FLAG_HAS_DEST;
            break;
        case 3:
            func_001072B8(unit);
            ((MapUnit *)unit)->flags &= ~2;
            /* Preserve the second retail flag read after the preceding mask store.
               This is a compiler scheduling requirement, not an asynchronous-state claim. */
            stop_flags = *(volatile u32 *)unit;
            ((MapUnit *)unit)->bytes_90[1] = 0;
            *(s32 *)&((MapUnit *)unit)->words_7c[2] = -1;
            ((MapUnit *)unit)->words_7c[3] = 0;
            ((MapUnit *)unit)->bytes_90[2] = 1;
            ((MapUnit *)unit)->float_9c = -1.0f;
            stop_flags &= ~MAP_UNIT_FLAG_HAS_DEST;
            ((MapUnit *)unit)->flags = stop_flags;
            break;
        default:
            /*
             * This view starts four rows before the loaded table. Code 4 therefore
             * selects the first row. There is no upper bound check on direct wake.
             */
            eset_apply_section2_node(unit, &D_801F0E76[((MapUnit *)unit)->eset_node_id]);
            break;
        }
    }
}

/* === Waypoints decoded from ESET === */

/* By-value publishers retain each point across the cleanup call. Count-three
   publishers carry the middle components as raw words, as in the retail copy. */
/* Convert decoded XZ to a cell using the four floats in WakeBounds. */
static inline s32 wake_grid_cell(f32 x, f32 z)
{
    f32 base_z;
    f32 base_x;
    /* Keep the member reads with each point conversion. The typed view retains
       the observed bound reloads across the preceding point stores. */
    base_z = D_801F0D98.field_04;
    z -= base_z;
    z *= 64.0f;
    z /= D_801F0D98.field_0C - base_z;
    base_x = D_801F0D98.field_00;
    x -= base_x;
    x *= 64.0f;
    x /= D_801F0D98.field_08 - base_x;
    return ((s32)z << 6) + (s32)x;
}

/* Install one ordinary point. The caller passes tag 1 as the initial cursor. */
static inline void wake_publish1_mode0(MapUnit *unit, f32 x0, f32 y0, f32 z0, s32 tag)
{
    u32 flags;

    func_001072B8(unit);
    flags = unit->flags;
    unit->words_7c[2] = -1;
    unit->words_7c[1] = -1;
    unit->bytes_90[1] = 0;
    unit->words_7c[3] = 0;
    unit->bytes_90[2] = 0;
    unit->flags = flags & ~2;
    unit->waypoint_pos[0] = x0;
    unit->waypoint_pos[1] = y0;
    unit->waypoint_pos[2] = z0;
    unit->words_58[0] = wake_grid_cell(x0, z0);
    unit->field_20 = 1;
    unit->word_24 = tag;
    unit->flags &= ~4;
    unit->flags &= ~0x200;
    unit->flags |= 2;
    unit->flags &= ~MAP_UNIT_FLAG_HAS_DEST;
}

/* Install one pursuit point and leave the acquired target empty. */
static inline void wake_publish1_mode1(MapUnit *unit, f32 x0, f32 y0, f32 z0, s32 tag)
{
    u32 flags;

    func_001072B8(unit);
    flags = unit->flags;
    unit->bytes_90[1] = 0;
    unit->words_7c[2] = -1;
    unit->words_7c[1] = -1;
    unit->words_7c[3] = 0;
    unit->bytes_90[2] = 0;
    unit->flags = flags & ~2;
    unit->waypoint_pos[0] = x0;
    unit->waypoint_pos[1] = y0;
    unit->waypoint_pos[2] = z0;
    unit->words_58[0] = wake_grid_cell(x0, z0);
    unit->field_20 = 1;
    unit->bytes_90[1] = 1;
    unit->word_24 = tag;
    unit->words_7c[2] = -1;
    unit->flags &= ~4;
    unit->flags &= ~0x200;
    unit->flags |= 2;
    unit->flags &= ~MAP_UNIT_FLAG_HAS_DEST;
}

/* Install one avoidance point and start the counter at 90. */
static inline void wake_publish1_mode2(MapUnit *unit, f32 x0, f32 y0, f32 z0, s32 tag)
{
    u32 flags;

    func_001072B8(unit);
    flags = unit->flags;
    unit->bytes_90[1] = 0;
    unit->words_7c[2] = -1;
    unit->words_7c[1] = -1;
    unit->words_7c[3] = 0;
    unit->bytes_90[2] = 0;
    unit->flags = flags & ~2;
    unit->waypoint_pos[0] = x0;
    unit->waypoint_pos[1] = y0;
    unit->waypoint_pos[2] = z0;
    unit->words_58[0] = wake_grid_cell(x0, z0);
    unit->field_20 = 1;
    unit->bytes_90[1] = 2;
    unit->words_7c[3] = 90;
    unit->word_24 = tag;
    unit->words_7c[2] = -1;
    unit->flags &= ~4;
    unit->flags &= ~0x200;
    unit->flags |= 2;
    unit->flags &= ~MAP_UNIT_FLAG_HAS_DEST;
}

/* Install two ordinary points and their cells, starting at cursor tag. */
static inline void wake_publish2_mode0(MapUnit *unit, f32 x0, f32 y0, f32 z0, f32 x1, f32 y1, f32 z1, s32 tag)
{
    u32 flags;

    func_001072B8(unit);
    flags = unit->flags;
    unit->words_7c[2] = -1;
    unit->words_7c[1] = -1;
    unit->bytes_90[1] = 0;
    unit->words_7c[3] = 0;
    unit->bytes_90[2] = 0;
    unit->flags = flags & ~2;
    unit->waypoint_pos[0] = x0;
    unit->waypoint_pos[1] = y0;
    unit->waypoint_pos[2] = z0;
    unit->words_58[0] = wake_grid_cell(x0, z0);
    unit->floats_34[0] = x1;
    unit->floats_34[1] = y1;
    unit->floats_34[2] = z1;
    unit->words_58[1] = wake_grid_cell(x1, z1);
    unit->field_20 = 2;
    unit->word_24 = tag;
    unit->flags &= ~4;
    unit->flags &= ~0x200;
    unit->flags |= 2;
    unit->flags &= ~MAP_UNIT_FLAG_HAS_DEST;
}

/* Install two pursuit points and clear both previous target indices. */
static inline void wake_publish2_mode1(MapUnit *unit, f32 x0, f32 y0, f32 z0, f32 x1, f32 y1, f32 z1, s32 tag)
{
    u32 flags;

    func_001072B8(unit);
    flags = unit->flags;
    unit->bytes_90[1] = 0;
    unit->words_7c[2] = -1;
    unit->words_7c[1] = -1;
    unit->words_7c[3] = 0;
    unit->bytes_90[2] = 0;
    unit->flags = flags & ~2;
    unit->waypoint_pos[0] = x0;
    unit->waypoint_pos[1] = y0;
    unit->waypoint_pos[2] = z0;
    unit->words_58[0] = wake_grid_cell(x0, z0);
    unit->floats_34[0] = x1;
    unit->floats_34[1] = y1;
    unit->floats_34[2] = z1;
    unit->words_58[1] = wake_grid_cell(x1, z1);
    unit->field_20 = 2;
    unit->flags &= ~4;
    unit->flags &= ~0x200;
    unit->flags |= 2;
    unit->flags &= ~MAP_UNIT_FLAG_HAS_DEST;
    unit->word_24 = tag;
    unit->bytes_90[1] = 1;
    unit->words_7c[2] = -1;
}

/* Install two avoidance points and start the route counter at 90. */
static inline void wake_publish2_mode2(MapUnit *unit, f32 x0, f32 y0, f32 z0, f32 x1, f32 y1, f32 z1, s32 tag)
{
    u32 flags;

    func_001072B8(unit);
    flags = unit->flags;
    unit->bytes_90[1] = 0;
    unit->words_7c[2] = -1;
    unit->words_7c[1] = -1;
    unit->words_7c[3] = 0;
    unit->bytes_90[2] = 0;
    unit->flags = flags & ~2;
    unit->waypoint_pos[0] = x0;
    unit->waypoint_pos[1] = y0;
    unit->waypoint_pos[2] = z0;
    unit->words_58[0] = wake_grid_cell(x0, z0);
    unit->floats_34[0] = x1;
    unit->floats_34[1] = y1;
    unit->floats_34[2] = z1;
    unit->words_58[1] = wake_grid_cell(x1, z1);
    unit->field_20 = 2;
    unit->flags &= ~4;
    unit->flags &= ~0x200;
    unit->flags |= 2;
    unit->flags &= ~MAP_UNIT_FLAG_HAS_DEST;
    unit->word_24 = tag;
    unit->bytes_90[1] = 2;
    unit->words_7c[2] = -1;
    unit->words_7c[3] = 90;
}

/* Install three ordinary points, preserving all three height bit patterns. */
static inline void wake_publish3_mode0(MapUnit *unit, f32 x0, u32 y0, f32 z0, f32 x1, u32 y1, f32 z1, f32 x2, u32 y2, f32 z2, s32 tag)
{
    u32 flags;

    func_001072B8(unit);
    flags = unit->flags;
    unit->words_7c[2] = -1;
    unit->words_7c[1] = -1;
    unit->bytes_90[1] = 0;
    unit->words_7c[3] = 0;
    unit->bytes_90[2] = 0;
    unit->flags = flags & ~2;
    unit->waypoint_pos[0] = x0;
    *(u32 *)&unit->waypoint_pos[1] = y0;
    unit->waypoint_pos[2] = z0;
    unit->words_58[0] = wake_grid_cell(x0, z0);
    unit->floats_34[0] = x1;
    *(u32 *)&unit->floats_34[1] = y1;
    unit->floats_34[2] = z1;
    unit->words_58[1] = wake_grid_cell(x1, z1);
    unit->floats_34[3] = x2;
    *(u32 *)&unit->floats_34[4] = y2;
    unit->floats_34[5] = z2;
    unit->words_58[2] = wake_grid_cell(x2, z2);
    unit->field_20 = 3;
    unit->word_24 = tag;
    unit->flags &= ~4;
    unit->flags &= ~0x200;
    unit->flags |= 2;
    unit->flags &= ~MAP_UNIT_FLAG_HAS_DEST;
}

/* Install three pursuit points before selecting route mode 1. */
static inline void wake_publish3_mode1(MapUnit *unit, f32 x0, u32 y0, f32 z0, f32 x1, u32 y1, f32 z1, f32 x2, u32 y2, f32 z2, s32 tag)
{
    u32 flags;

    func_001072B8(unit);
    flags = unit->flags;
    unit->bytes_90[1] = 0;
    unit->words_7c[2] = -1;
    unit->words_7c[1] = -1;
    unit->words_7c[3] = 0;
    unit->bytes_90[2] = 0;
    unit->flags = flags & ~2;
    unit->waypoint_pos[0] = x0;
    *(u32 *)&unit->waypoint_pos[1] = y0;
    unit->waypoint_pos[2] = z0;
    unit->words_58[0] = wake_grid_cell(x0, z0);
    unit->floats_34[0] = x1;
    *(u32 *)&unit->floats_34[1] = y1;
    unit->floats_34[2] = z1;
    unit->words_58[1] = wake_grid_cell(x1, z1);
    unit->floats_34[3] = x2;
    *(u32 *)&unit->floats_34[4] = y2;
    unit->floats_34[5] = z2;
    unit->words_58[2] = wake_grid_cell(x2, z2);
    unit->field_20 = 3;
    unit->word_24 = tag;
    unit->flags &= ~4;
    unit->flags &= ~0x200;
    unit->flags |= 2;
    unit->flags &= ~MAP_UNIT_FLAG_HAS_DEST;
    unit->bytes_90[1] = 1;
    unit->words_7c[2] = -1;
}

/* Install three avoidance points, then set mode 2 and the counter at +0x88. */
static inline void wake_publish3_mode2(MapUnit *unit, f32 x0, u32 y0, f32 z0, f32 x1, u32 y1, f32 z1, f32 x2, u32 y2, f32 z2, s32 tag)
{
    u32 flags;

    func_001072B8(unit);
    flags = unit->flags;
    unit->bytes_90[1] = 0;
    unit->words_7c[2] = -1;
    unit->words_7c[1] = -1;
    unit->words_7c[3] = 0;
    unit->bytes_90[2] = 0;
    unit->flags = flags & ~2;
    unit->waypoint_pos[0] = x0;
    *(u32 *)&unit->waypoint_pos[1] = y0;
    unit->waypoint_pos[2] = z0;
    unit->words_58[0] = wake_grid_cell(x0, z0);
    unit->floats_34[0] = x1;
    *(u32 *)&unit->floats_34[1] = y1;
    unit->floats_34[2] = z1;
    unit->words_58[1] = wake_grid_cell(x1, z1);
    unit->floats_34[3] = x2;
    *(u32 *)&unit->floats_34[4] = y2;
    unit->floats_34[5] = z2;
    unit->words_58[2] = wake_grid_cell(x2, z2);
    unit->field_20 = 3;
    unit->word_24 = tag;
    unit->flags &= ~4;
    unit->flags &= ~0x200;
    unit->flags |= 2;
    unit->flags &= ~MAP_UNIT_FLAG_HAS_DEST;
    unit->bytes_90[1] = 2;
    unit->words_7c[2] = -1;
    unit->words_7c[3] = 90;
}

/* === Section 2 actions === */

/*
 * Apply record to unit. Byte 1 selects a mode update, a route or deactivation. Byte 2
 * selects route behavior and byte 3 controls the idle order or destination retention.
 * The transition data starting at byte 10 is read separately.
 */
static void eset_apply_section2_node(RuntimeUnit *unit, WakeRecord18 *record) {
    f32 points[9];
    f32 *height_point;
    f32 *previous_point;
    f32 *first_point;
    f32 first_z;
    f32 first_z_before_nudge;
    f32 second_z_before_nudge;
    f32 third_z_before_nudge;
    f32 first_x;
    f32 first_z_after_nudge;
    f32 second_z_after_nudge;
    f32 third_z_after_nudge;
    s32 member_offset;
    s32 count;
    u8 first_value;
    u8 second_value;
    u8 third_value;
    u8 command_flag;
    u8 publication_flag;
    u8 kind;
    u8 mode;
    f32 *current_point;
    f32 *current_point_2;
    f32 *previous_point_2;
    f32 *second_point;
    f32 *third_point;

    kind = record->bytes[1];
    switch (kind) {
    case 0:
        /*
         * Kind 0 uses the position already saved at wake. An idle command of 2 keeps
         * that destination and leaves idle mode zero.
         */
        ((MapUnit *)unit)->bytes_90[1] = (u8) record->bytes[2];
        command_flag = record->bytes[3];
        ((MapUnit *)unit)->bytes_90[2] = command_flag;
        if ((command_flag & 0xFF) == 2) {
            ((MapUnit *)unit)->bytes_90[2] = 0U;
            ((MapUnit *)unit)->flags |= MAP_UNIT_FLAG_HAS_DEST;
            return;
        }
        return;
    case 1:
        /*
         * Kind 1 reads consecutive pairs at bytes 4, 6 and 8. A zero first byte ends
         * the sequence, so later pairs cannot fill a gap.
         */
        first_value = record->bytes[4];
        count = 0;
        if (first_value != 0) {
            count = 1;
            if (record->bytes[5] != 0) {
                /*
                 * Two nonzero bytes encode X and Z as fractions of their spans in units
                 * of 1/256. Sample Y at the decoded position.
                 */
                first_x = D_801F0D98.field_00 + (((D_801F0D98.field_08 - D_801F0D98.field_00) * (f32)first_value) / 256.0f);
                points[0] = first_x;
                first_z = D_801F0D98.field_04 + (((D_801F0D98.field_0C - D_801F0D98.field_04) * (f32)record->bytes[5]) / 256.0f);
                points[2] = first_z;
                height_point = &points[0];
                {
                    /* One store after the call paths join keeps the destination
                       pointer live; the compiler duplicates it into jump delay slots. */
                    f32 height;
                    if (((MapUnit *)unit)->unit_kind == 1)
                        height = func_000F3428(D_800E7AB9, first_x, first_z);
                    else
                        height = func_000F315C(D_800E7AB9, first_x, first_z);
                    height_point[1] = height;
                }
            } else {
                /* A zero second byte makes the first a one based site number. */
                func_0012EA80(first_value - 1, &points[0]);
            }
            first_point = &points[(count - 1) * 3];
            /*
             * For exact XZ coincidence, move Z by 0.0001 after sampling height. Add
             * only if the result in double precision stays below the upper bound.
             * Otherwise subtract.
             */
            if (((MapUnit *)unit)->pos[0] == first_point[0]) {
                if (((MapUnit *)unit)->pos[2] == first_point[2]) {
                    first_z_before_nudge = first_point[2];
                    if (((f64) first_z_before_nudge + D_801EE610) < (f64) D_801F0D98.field_0C) {
                        first_z_after_nudge = 0.0001f;
                        first_z_after_nudge = first_z_before_nudge + first_z_after_nudge;
                    } else {
                        first_z_after_nudge = 0.0001f;
                        first_z_after_nudge = first_z_before_nudge - first_z_after_nudge;
                    }
                    first_point[2] = first_z_after_nudge;
                }
            }
            /*
             * The next pair uses the same coordinate or site encoding. Compare with the
             * preceding point after its possible adjustment.
             */
            second_value = record->bytes[6];
            if (second_value != 0) {
                count++;
                if (record->bytes[7] != 0) {
                    second_point = &points[(count - 1) * 3];
                    second_point[0] = D_801F0D98.field_00 + (((D_801F0D98.field_08 - D_801F0D98.field_00) * (f32)second_value) / 256.0f);
                    second_point[2] = D_801F0D98.field_04 + (((D_801F0D98.field_0C - D_801F0D98.field_04) * (f32)record->bytes[7]) / 256.0f);
                    height_point = second_point;
                    {
                        f32 height;
                        if (((MapUnit *)unit)->unit_kind == 1)
                            height = func_000F3428(D_800E7AB9, points[3], points[5]);
                        else
                            height = func_000F315C(D_800E7AB9, points[3], points[5]);
                        height_point[1] = height;
                    }
                } else {
                    func_0012EA80(second_value - 1, &points[3]);
                }
                if (count == 1) {
                    if ((((MapUnit *)unit)->pos[0] == points[0]) && (((MapUnit *)unit)->pos[2] == points[2])) {
                        if (((f64) points[2] + D_801EE618) < (f64) D_801F0D98.field_0C) {
                            points[2] += 0.0001f;
                        } else {
                            points[2] -= 0.0001f;
                        }
                    }
                } else {
                    previous_point = &points[(count - 2) * 3];
                    current_point = &points[(count - 1) * 3];
                    if (previous_point[0] == current_point[0]) {
                        if (previous_point[2] == current_point[2]) {
                            second_z_before_nudge = current_point[2];
                            if (((f64) second_z_before_nudge + D_801EE620) < (f64) D_801F0D98.field_0C) {
                                second_z_after_nudge = 0.0001f;
                        second_z_after_nudge = second_z_before_nudge + second_z_after_nudge;
                            } else {
                                second_z_after_nudge = 0.0001f;
                        second_z_after_nudge = second_z_before_nudge - second_z_after_nudge;
                            }
                            current_point[2] = second_z_after_nudge;
                        }
                    }
                }
                /*
                 * The third pair ends at byte 9, just before the first condition
                 * reference.
                 */
                third_value = record->bytes[8];
                if (third_value != 0) {
                    count++;
                    if (record->bytes[9] != 0) {
                        third_point = &points[(count - 1) * 3];
                        third_point[0] = D_801F0D98.field_00 + (((D_801F0D98.field_08 - D_801F0D98.field_00) * (f32)third_value) / 256.0f);
                        third_point[2] = D_801F0D98.field_04 + (((D_801F0D98.field_0C - D_801F0D98.field_04) * (f32)record->bytes[9]) / 256.0f);
                        height_point = third_point;
                    {
                        f32 height;
                        if (((MapUnit *)unit)->unit_kind == 1)
                            height = func_000F3428(D_800E7AB9, points[6], points[8]);
                        else
                            height = func_000F315C(D_800E7AB9, points[6], points[8]);
                        height_point[1] = height;
                    }
                    } else {
                        func_0012EA80(third_value - 1, &points[6]);
                    }
                    if (count == 1) {
                        if ((((MapUnit *)unit)->pos[0] == points[0]) && (((MapUnit *)unit)->pos[2] == points[2])) {
                            if (((f64) points[2] + D_801EE628) < (f64) D_801F0D98.field_0C) {
                                points[2] += 0.0001f;
                            } else {
                                points[2] -= 0.0001f;
                            }
                        }
                    } else {
                        previous_point_2 = &points[(count - 2) * 3];
                        current_point_2 = &points[(count - 1) * 3];
                        if (previous_point_2[0] == current_point_2[0]) {
                            if (previous_point_2[2] == current_point_2[2]) {
                                third_z_before_nudge = current_point_2[2];
                                if (((f64) third_z_before_nudge + D_801EE630) < (f64) D_801F0D98.field_0C) {
                                    third_z_after_nudge = 0.0001f;
                        third_z_after_nudge = third_z_before_nudge + third_z_after_nudge;
                                } else {
                                    third_z_after_nudge = 0.0001f;
                        third_z_after_nudge = third_z_before_nudge - third_z_after_nudge;
                                }
                                current_point_2[2] = third_z_after_nudge;
                            }
                        }
                    }
                }
            }
        }
        /*
         * Only modes 0, 1 and 2 install routes and reach publication_done. With no
         * points each recognized mode clears the route mode.
         */
        mode = record->bytes[2];
        switch (mode) {
        case 0:
            switch (count) {
            case 1:
                wake_publish1_mode0((MapUnit *)unit, points[0], points[1], points[2], 1);
                break;
            case 2:
                wake_publish2_mode0((MapUnit *)unit, points[0], points[1], points[2], points[3], points[4], points[5], 1);
                break;
            case 3:
                wake_publish3_mode0((MapUnit *)unit, points[0], *(u32 *)&points[1], points[2], points[3], *(u32 *)&points[4], points[5], points[6], *(u32 *)&points[7], points[8], 1);
                break;
            default:
                ((MapUnit *)unit)->bytes_90[1] = 0;
                break;
            }
            goto publication_done;
        case 1:
            switch (count) {
            case 1:
                wake_publish1_mode1((MapUnit *)unit, points[0], points[1], points[2], 1);
                break;
            case 2:
                wake_publish2_mode1((MapUnit *)unit, points[0], points[1], points[2], points[3], points[4], points[5], 1);
                break;
            case 3:
                wake_publish3_mode1((MapUnit *)unit, points[0], *(u32 *)&points[1], points[2], points[3], *(u32 *)&points[4], points[5], points[6], *(u32 *)&points[7], points[8], 1);
                break;
            default:
                ((MapUnit *)unit)->bytes_90[1] = 0;
                break;
            }
            goto publication_done;
        case 2:
            switch (count) {
            case 1:
                wake_publish1_mode2((MapUnit *)unit, points[0], points[1], points[2], 1);
                break;
            case 2:
                wake_publish2_mode2((MapUnit *)unit, points[0], points[1], points[2], points[3], points[4], points[5], 1);
                break;
            case 3:
                wake_publish3_mode2((MapUnit *)unit, points[0], *(u32 *)&points[1], points[2], points[3], *(u32 *)&points[4], points[5], points[6], *(u32 *)&points[7], points[8], 1);
                break;
            default:
                ((MapUnit *)unit)->bytes_90[1] = 0;
                break;
            }
        publication_done:
            /*
             * Byte 3 replaces the idle mode cleared by the route helpers. Value 2
             * retains the endpoint instead of enabling idle avoidance.
             */
            publication_flag = record->bytes[3];
            ((MapUnit *)unit)->bytes_90[2] = publication_flag;
            if ((publication_flag & 0xFF) == 2) {
                ((MapUnit *)unit)->bytes_90[2] = 0;
                ((MapUnit *)unit)->flags |= MAP_UNIT_FLAG_HAS_DEST;
            }
            break;
        }
        /*
         * A retained destination takes the final stored point and cell. Supply at least
         * one point for this option because the code indexes count minus one even after
         * a zero point action.
         */
        if (((MapUnit *)unit)->flags & MAP_UNIT_FLAG_HAS_DEST) {
            ((WakeOwnerView *)unit)->backup_x = ((WakeOwnerView *)unit)->points[((WakeOwnerView *)unit)->count - 1].x;
            ((WakeOwnerView *)unit)->backup_y = ((WakeOwnerView *)unit)->points[((WakeOwnerView *)unit)->count - 1].y;
            ((WakeOwnerView *)unit)->backup_z = ((WakeOwnerView *)unit)->points[((WakeOwnerView *)unit)->count - 1].z;
            ((WakeOwnerView *)unit)->backup_cell = ((WakeOwnerView *)unit)->cells[((WakeOwnerView *)unit)->count - 1];
            return;
        }
        break;
    case 2:
        /*
         * Kind 2 clears active and squad deployment but preserves wakeability, allowing
         * the gate code to consider this unit again.
         */
        ((MapUnit *)unit)->flags &= ~MAP_UNIT_FLAG_ACTIVE;
        member_offset = ((MapUnit *)unit)->squad_index * 0x19;
        ((u8 *)D_801971F1)[member_offset] = (s8) (((u8 *)D_801971F1)[member_offset] & 0xFB);
        break;
    }
}

/* === Section 3 conditions === */

/* Retained edge-only overlay interface, with the retail call's explicit a0 input. */
/*
 * Evaluate a one based row for unit and return 1 for true or 0 for false. Some
 * successes consume a bit or set a flag immediately, even if another condition or the
 * population test later blocks the transition.
 */
static s32 eset_evaluate_section3_condition(s32 row, MapUnit *unit)
{
    s32 kind;
    /* Both coordinate producers feed the same integer cast/comparison tail. */
    s32 cell_10, cell_08;
    MapUnit *other;

    /*
     * Use the row position for both kind lookup and bit selection. The producer in
     * func_0010ADB8 uses the ID in byte 0 for its bit mask. Keep IDs aligned with
     * positions 1 through 16 when editing the table.
     */
    row--;
    kind = D_801F0E1A[row][0];
    if (kind == 27) {
        /*
         * Kind 27 compares a one based site parameter with location only while the
         * route bit is clear.
         */
        if (!(unit->flags & 2)) {
            if (unit->location == D_801F0E1F[row][0] - 1) return 1;
        }
        return 0;
    } else if (kind == 25) {
        /*
         * Kind 25 requires every living, nonpetrified character in slots 0 through 4 to
         * have at least maximum HP and zero fatigue. Empty, dead, petrified and soldier
         * entries cannot fail it. An empty qualifying set passes.
         */
        /* Inspect the persistent member's HP, fatigue and status. */
        s32 valid = 1;
        u8 *member = D_801971F2[unit->squad_index];
        u8 *end = member + 5;
        do {
            s32 member_index = *member;
            if (member_index != 0) {
                u32 hp;
                if (member_index >= 100) goto next_member;
                hp = D_80195578[member_index][0];
                if (hp != 0 && !(D_80195593[member_index][0] & 4)) {
                    /*
                     * Negated comparisons preserve valid on success and clear it
                     * permanently on either failure.
                     */
                    valid &= -(hp >= D_80195576[member_index][0]);
                    valid &= -(D_80195592[member_index][0] == 0);
                }
            }
next_member:
            member++;
        } while ((s32)member < (s32)end);
        return valid != 0;
    } else if (kind == 26) {
        u32 flags;
        /*
         * Kind 26 consumes the low clash mark only if func_801DD2B0 passes.
         * stage_prepare_battle_clash sets this mark on the regular second unit and on a
         * first unit with squad index at least 30.
         */
        if (func_801DD2B0(unit) != 0) {
            flags = unit->flags;
            if (flags & 0x01000000) {
                unit->flags = flags & ~0x01000000;
                return 1;
            }
        }
        return 0;
    } else if (kind == 24) {
        /*
         * Kind 24 can pass before arrival. A one point route already has count equal to
         * cursor at setup. No waypoints also passes.
         */
        u32 state = unit->field_20;
        if (state == unit->word_24) return 1;
        return state == 0;
    } else if (kind == 16) {
        f32 scaled_10, scaled_08;
        u32 lower_10, upper_08;
        f32 span_08;
        /*
         * Kind 16 maps the evaluating unit into the 256 step ESET coordinate system.
         * Compare truncated X and Z with both ends of the rectangle included.
         */
        scaled_10 = unit->pos[2];
        scaled_10 -= D_801F0D9C[0];
        scaled_10 *= 256.0f;
        scaled_10 /= D_801F0DA4 - D_801F0D9C[0];
        span_08 = D_801F0DA0 - D_801F0D98.field_00;
        scaled_08 = ((unit->pos[0] - D_801F0D98.field_00) * 256.0f) / span_08;
        /* These are the E1C/E1D bytes through the existing ten-byte row view.
           The distinct view keeps this producer separate until the shared tail. */
        lower_10 = D_801F0E1A[row][2];
        upper_08 = D_801F0E1A[row][3];
        {
            u32 lower_08, upper_10;
            cell_10 = (s32)scaled_10;
            cell_08 = (s32)scaled_08;
            /* Row bytes 2 through 5 give minimum X, minimum Z, maximum X and maximum Z. */
            lower_08 = D_801F0E1B[row][0];
            upper_10 = D_801F0E1E[row][0];
            if ((cell_08 >= (s32)lower_08) & ((s32)upper_08 >= cell_08)) {
                if ((cell_10 >= (s32)lower_10) & ((s32)upper_10 >= cell_10)) {
                    return 1;
                }
            }
            return 0;
        }
    } else if (kind == 23) {
        f32 scaled_10, scaled_08;
        u32 lower_10, upper_08;
        f32 span_08;
        /*
         * Kind 23 uses byte 6 directly as a unit table index. Test that unit against
         * the same inclusive rectangle without checking its active flag.
         */
        other = g_map_unit_ptrs[D_801F0E1F[row][0]];
        scaled_10 = ((other->pos[2] - D_801F0D9C[0]) * 256.0f) /
                    (D_801F0DA4 - D_801F0D9C[0]);
        span_08 = D_801F0DA0 - D_801F0D98.field_00;
        scaled_08 = ((other->pos[0] - D_801F0D98.field_00) * 256.0f) / span_08;
        lower_10 = D_801F0E1C[row][0];
        upper_08 = D_801F0E1D[row][0];
        {
            u32 lower_08, upper_10;
            cell_10 = (s32)scaled_10;
            cell_08 = (s32)scaled_08;
            lower_08 = D_801F0E1B[row][0];
            upper_10 = D_801F0E1E[row][0];
            if ((cell_08 >= (s32)lower_08) & ((s32)upper_08 >= cell_08)) {
                if ((cell_10 >= (s32)lower_10) & ((s32)upper_10 >= cell_10)) {
                    return 1;
                }
            }
            return 0;
        }
    } else if (kind == 21) {
        u32 flags;
        /* Kind 21 consumes the high clash mark. The signed comparison tests bit 31. */
        flags = unit->flags;
        if ((s32)flags < 0) {
            unit->flags = flags & 0x7FFFFFFF;
            return 1;
        }
        return 0;
    } else if (kind == 22) {
        u32 flags;
        flags = unit->flags;
        /*
         * Kind 22 requires an exact clock hour and a clear MOVING bit. Success sets
         * that same movement flag, so another read needs it cleared again.
         */
        if (!(flags & 0x00040000) && g_stage_clock_hour == D_801F0E1F[row][0]) {
            unit->flags = flags | 0x00040000;
            return 1;
        }
        return 0;
    } else {
        /*
         * Other kinds read a bit by row position. func_0010ADB8 updates the bits after
         * scanning through slot 49. Kinds 2 and 3 can pass when no unit matched. Kinds
         * 5, 9, 12 and 14 clear their old result before recomputation.
         */
        u16 *event_bits = &D_801F0EBA;
        s32 bits = *event_bits;
        if ((bits >> row) & 1) {
            /*
             * Kind 9 alone consumes a successful bit here. Its producer requires a
             * nonzero active count no greater than byte 6. Victory mode 2 tests that
             * count for zero after the defeat checks in
             * stage_map_events_and_outcomes.c.
             */
            if (kind == 9) *event_bits = bits & ~(1 << row);
            return 1;
        }
        return 0;
    }
}

/* === Section 2 gate selection === */

/*
 * Return fallback for ordinary actions. A kind 2 action additionally requires ready,
 * which accounts for available deployment slots.
 */
static inline s32 return_qualified_fallback(u8 mode_two, s32 ready, s32 fallback)
{
    if (!mode_two || (ready & mode_two)) {
        return fallback;
    }
    return 0;
}

/*
 * Evaluate condition first, including its side effects. Only a true result reaches the
 * capacity check for fallback.
 */
static inline s32 eval_and_return_fallback(s32 condition, MapUnit *unit, u8 mode_two, s32 ready, s32 fallback)
{
    if (!eset_evaluate_section3_condition(condition, unit)) {
        return 0;
    }
    return return_qualified_fallback(mode_two, ready, fallback);
}

/* Move the stage 0x36 cycle from clear_flag to set_flag and clear flags 25 and 27. */
static inline void advance_gate_cycle(s32 clear_flag, s32 set_flag)
{
    func_0005c090(25, 0);
    func_0005c090(clear_flag, 0);
    func_0005c090(set_flag, 1);
    func_0005c090(27, 0);
}

/*
 * Resolve unit's current node without writing its new code here. Zero means no
 * transition. In func_00105CC0, 0xFF clears wakeability and invokes defeat cleanup.
 * Other nonzero results replace the node and trigger a wake. The caller skips normal
 * gates during a supply diversion.
 */
s32 eset_resolve_section2_gate(MapUnit *unit)
{
    s32 code = unit->eset_node_id;
    u8 mode_two;
    s32 ready;
    s32 index;
    s32 fallback;
    /* All result paths return before the descriptor is needed again.
       Keep their disjoint storage together for the retail saved-register reuse. */
    union {
        u8 *descriptor;
        s32 result;
    } record_value;
    s32 kind;
    s32 accumulated;
    s32 condition;

    /*
     * Codes below 4 have no table gate. Codes 20 and above map directly to code minus
     * 19 if the active count is below 15, before the flag and legion checks.
     */
    if (code < 4) {
        return 0;
    }
    if (code >= 20) {
        if (D_801F0FDE < 15) {
            return code - 19;
        }
        return 0;
    }
    /* For table codes 4 through 19, either active or wakeable suffices at this point. */
    if (!(unit->flags & (MAP_UNIT_FLAG_ACTIVE | MAP_UNIT_FLAG_WAKEABLE))) {
        return 0;
    }
    index = code - 4;
    /* The byte carries the descriptor mode before becoming the mode-two flag. */
    mode_two = D_801F0EBF[index][0];
    mode_two = mode_two == 2;
    ready = 0;
    /*
     * For action kind 2 count the free slots out of 15. A legion needs space for every
     * occupied squad slot, including its anchor. Four squads fit at 11 active units but
     * fail at 12.
     */
    if (mode_two) {
        if (D_801F0FDE < 15) {
            if (unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) {
                s32 available = 15 - D_801F0FDE;
                ready = available >= map_unit_count_legion_squads(unit);
            } else {
                ready = 1;
            }
        }
    }
    /* Node byte 17 must be nonzero even for branches that return a different byte. */
    fallback = D_801F0ECF[code - 4][0];
    if (fallback == 0) {
        return 0;
    }
    /*
     * The descriptor starts at node byte 10. Offsets 0, 2, 4 and 6 can hold references
     * A, B, C and D, with operators between them. The first kind lookup indexes A minus
     * one before the later zero check.
     */
    record_value.descriptor = D_801F0E80[code];
    kind = D_801F0E1A[record_value.descriptor[0] - 1][0];

    /*
     * Kind 14 first needs its condition bit. Test control of sites 1, 2, 3 and 6 in
     * that order. The first hit selects node byte 14, 15, 16 or 17 directly, bypassing
     * the usual capacity check. No hit falls through to the operators.
     */
    if (kind == 14) {
        if (!eset_evaluate_section3_condition(record_value.descriptor[0], unit)) {
            return 0;
        }
        if (D_801951F0 & 2) {
            return record_value.descriptor[4];
        }
        if (D_80195214 & 2) {
            return record_value.descriptor[5];
        }
        if (D_80195238 & 2) {
            goto return_row_six;
        }
        if (D_801952A4 & 2) {
            return record_value.descriptor[7];
        }
    } else if (kind == 20 && D_8018F481 == 0x36) {
        /*
         * Kind 20 on stage 0x36 uses scenario flags. With flag 20 clear, a qualifying
         * node initializes the cycle. Failed capacity here falls through to normal
         * condition handling.
         */
        if (!func_0005c110(20)) {
            if (!mode_two || (ready & mode_two)) {
                func_0005c090(21, 0);
                func_0005c090(22, 0);
                func_0005c090(23, 0);
                func_0005c090(24, 0);
                /*
                 * Codes 4, 8 and 6 select flags 22, 23 and 24 respectively and set 27.
                 * Other codes select 21 and clear 27.
                 */
                if (code == 4) {
                    func_0005c090(22, 1);
                    func_0005c090(27, 1);
                } else if (code == 8) {
                    func_0005c090(23, 1);
                    func_0005c090(27, 1);
                } else if (code == 6) {
                    func_0005c090(24, 1);
                    func_0005c090(27, 1);
                } else {
                    func_0005c090(21, 1);
                    func_0005c090(27, 0);
                }
                return fallback;
            }
        } else {
            /*
             * With flag 20 set, require flag 25, capacity and a matching pair of code
             * and cycle flag with 27 set. A miss returns zero.
             */
            record_value.result = 0;
            if (!func_0005c110(25)) {
                return 0;
            }
            if (mode_two && !(ready & mode_two)) {
                return 0;
            }
            /*
             * Advance 21 to 22 to 23 to 24 and back to 21. Each successful step returns
             * the same fallback byte.
             */
            if (code == 4 && func_0005c110(21) && func_0005c110(27)) {
                advance_gate_cycle(21, 22);
                record_value.result = fallback;
            } else if (code == 8 && func_0005c110(22) && func_0005c110(27)) {
                advance_gate_cycle(22, 23);
                record_value.result = fallback;
            } else if (code == 6 && func_0005c110(23) && func_0005c110(27)) {
                advance_gate_cycle(23, 24);
                record_value.result = fallback;
            } else if (code == 10 && func_0005c110(24) && func_0005c110(27)) {
                advance_gate_cycle(24, 21);
                record_value.result = fallback;
            }
            return record_value.result;
        }
    }

    /*
     * A zero first operator ends the expression at A. In the zero reference branch only
     * the count limit controls fallback, but the earlier kind lookup has already used
     * that reference.
     */
    if (record_value.descriptor[1] == 0) {
        condition = record_value.descriptor[0];
        if (condition != 0) {
            return eval_and_return_fallback(condition, unit, mode_two, ready, fallback);
        }
        return fallback & -(D_801F0FDE < 15);
    }

    /*
     * The last operator uses short circuit evaluation for AND (2) and OR (3). Earlier
     * combinations evaluate both operands, so their order matters for conditions that
     * consume marks.
     */
    accumulated = eset_evaluate_section3_condition(record_value.descriptor[0], unit);
    if (record_value.descriptor[3] == 0) {
        condition = record_value.descriptor[2];
        if (condition != 0) {
            /*
             * With only A and B, operator 1 chooses the alternate byte at offset 6 when
             * A passes. Only a failed A tests B for the normal fallback. Both results
             * still require capacity for kind 2.
             */
            if (record_value.descriptor[1] == 1) {
                if (!accumulated) {
                    return eval_and_return_fallback(condition, unit, mode_two, ready, fallback);
                }
                if (mode_two && !(ready & mode_two)) {
                    return 0;
                }
return_row_six:
                return record_value.descriptor[6];
            } else if (record_value.descriptor[1] == 2) {
                if (accumulated && eset_evaluate_section3_condition(condition, unit)) {
                    return return_qualified_fallback(mode_two, ready, fallback);
                }
                return 0;
            } else if (record_value.descriptor[1] == 3) {
                if (accumulated || eset_evaluate_section3_condition(condition, unit)) {
                    return return_qualified_fallback(mode_two, ready, fallback);
                }
                return 0;
            }
        } else {
            /*
             * A missing final operand B, C or D on its respective path reports the
             * error and loops forever.
             */
            func_00023940(D_801EE638);
            for (;;) {}
        }
    } else {
        /*
         * For a longer expression, combine A and B eagerly for operators 2 and 3. Other
         * intermediate operator values leave the running result alone.
         */
        if (record_value.descriptor[1] == 2) {
            accumulated &= eset_evaluate_section3_condition(record_value.descriptor[2], unit);
        } else if (record_value.descriptor[1] == 3) {
            accumulated |= eset_evaluate_section3_condition(record_value.descriptor[2], unit);
        }
        /* With no third operator, C is the final reference. */
        if (record_value.descriptor[5] == 0) {
            condition = record_value.descriptor[4];
            if (condition != 0) {
                u8 operation = record_value.descriptor[3];

                if (operation == 2) {
                    if (accumulated && eset_evaluate_section3_condition(condition, unit)) {
                        return return_qualified_fallback(mode_two, ready, fallback);
                    }
                    return 0;
                } else if (operation == 3) {
                    if (accumulated || eset_evaluate_section3_condition(condition, unit)) {
                        return return_qualified_fallback(mode_two, ready, fallback);
                    }
                    return 0;
                }
                return 0;
            } else {
                func_00023940(D_801EE638);
                for (;;) {}
            }
        } else {
            /*
             * Otherwise combine C eagerly. Descriptor offset 6 now holds condition D in
             * place of the alternate node code.
             */
            if (record_value.descriptor[3] == 2) {
                accumulated &= eset_evaluate_section3_condition(record_value.descriptor[4], unit);
            } else if (record_value.descriptor[3] == 3) {
                accumulated |= eset_evaluate_section3_condition(record_value.descriptor[4], unit);
            }
            condition = record_value.descriptor[6];
            if (condition != 0) {
                u8 operation = record_value.descriptor[5];

                /* The last operator must be 2 or 3 for a nonzero result here. */
                if (operation == 2) {
                    if (accumulated && eset_evaluate_section3_condition(condition, unit)) {
                        return return_qualified_fallback(mode_two, ready, fallback);
                    }
                    return 0;
                } else if (operation == 3) {
                    if (accumulated || eset_evaluate_section3_condition(condition, unit)) {
                        return return_qualified_fallback(mode_two, ready, fallback);
                    }
                    return 0;
                }
                return 0;
            } else {
                func_00023940(D_801EE638);
                for (;;) {}
            }
        }
    }
    return 0;
}

/* === Automatic squad supplies === */

/*
 * Try to cure member in the squad indexed by source_word. Both characters and soldiers
 * need positive HP and status bit 0x04. Consume the first item 6 to clear
 * petrification. Return 1 if used or 0 otherwise.
 */
s32 func_00123E38(s32 source_word, s32 member)
{
    s32 eligible = 0;
    s32 index;
    s32 count;
    SquadRecord *record;

    /*
     * func_00124B98 tries status, HP, fatigue and then a possible site diversion for
     * each member in turn. A successful item ends that pass before later members are
     * checked.
     */
    /* The aligned base preserves the retail indexed field loads and stores. */
    if (member < 100) {
        /*
         * Scenario character rows start at 0x80195560. Each spans 52 bytes, with HP at
         * +0x18 and status at +0x33.
         */
        u8 *row = (u8 *)0x80190000 + member * 52;
        if (*(u16 *)(row + 0x5578) != 0) {
            if ((row[0x5593] & 4) != 0)
                eligible = 1;
        }
    } else {
        u8 *row = (u8 *)0x80190000;
        /*
         * IDs from 100 use separate soldier HP and status arrays indexed by the full
         * ID.
         */
        if (*(u16 *)(row + member * 2 + 0x532C) != 0) {
            if ((row[member + 0x5480] & 4) != 0)
                eligible = 1;
        }
    }

    if (eligible != 0) {
        /*
         * The item search bound sums class capacities and one per soldier. These
         * routines do not clamp that sum to the ten slots in SquadRecord.
         */
        count = (u16)stage_map_calc_squad_item_capacity((u8)source_word);
        record = &g_squad_records[source_word];
        for (index = 0; index < count; ++index) {
            if (record->items[index] == 6) {
                if (member < 100) {
                    u8 *row = (u8 *)0x80190000 + member * 52;
                    row[0x5593] &= 0xFB;
                } else {
                    u8 *row = (u8 *)0x80190000;
                    row[member + 0x5480] &= 0xFB;
                }
                /* Separate used pointer lifetimes retain the retail induction. */
                {
                    /*
                     * Items start at +0x0D. Clear the selected slot before packing all
                     * remaining nonzero IDs in their original order.
                     */
                    u8 *clear_entry = (u8 *)record + index;
                    clear_entry[13] = 0;
                }
                stage_squad_compact_items(record);
                /*
                 * Only bit 0x20 gates the extra calls after consumption, including the
                 * reset of all unit paths. The item is already spent.
                 */
                if ((g_map_unit_ptrs[source_word]->flags & 0x20) != 0) {
                    stage_map_clear_all_unit_paths();
                    func_00147FB8(6, source_word);
                    func_0015DF10(19);
                }
                break;
            }
        }
        /* Retain the shared result register; exhaustion returns zero. */
        eligible &= -(index != count);
    }
    return eligible;
}

/*
 * Try to heal a living character in squad source_word. Selector 1 raises the strict HP
 * threshold from 25 percent to 35 percent of maximum. Return 1 after spending the first
 * matching item or 0 if none was used. Soldiers can receive group healing but cannot
 * trigger it.
 */
s32 func_00124018(s32 source_word, s32 selector, s32 member)
{
    /* This default also supplies the retail setup before the prologue. */
    f32 ratio = 0.25f;
    s32 eligible;
    s32 index;
    s32 count;
    SquadRecord *record;

    /*
     * The selector comes from +0xBB. The separate site diversion check in func_00124520
     * uses HP thresholds of 75, 50 and 25 percent for selectors 1, 2 and 3. Selector 4
     * disables that diversion check.
     */
    if (selector == 1)
        ratio = 0.35f;
    eligible = 0;
    if (member < 100) {
        u8 *row = (u8 *)0x80190000 + member * 52;
        s32 current = *(u16 *)(row + 0x5578);
        if (current != 0) {
            /*
             * Maximum HP is two bytes before current HP in the scenario character row.
             * Equality at the selected threshold does not qualify.
             */
            f32 reference = (f32)*(u16 *)(row + 0x5576);
            if ((f32)current < ratio * reference)
                eligible = 1;
        }
    }

    if (eligible != 0) {
        count = (u16)stage_map_calc_squad_item_capacity((u8)source_word);
        record = &g_squad_records[source_word];
        /*
         * Inventory order decides between item 1 (+100 to member), item 2 (+300 to
         * member) and item 3 (+150 per living slot). Each sum narrows to 16 bits before
         * the cap comparison.
         */
        for (index = 0; index < count; ++index) {
            u8 *entry = (u8 *)record + index;
            s32 value = entry[13];
            if (value == 1) {
                u8 *row = (u8 *)0x80190000 + member * 52;
                u32 next = *(u16 *)(row + 0x5578) + 100;
                u32 reference = *(u16 *)(row + 0x5576);
            /* Wrap to 16 bits before comparing with the reference. */
                *(u16 *)(row + 0x5578) = next;
                if ((u16)next > reference)
                    *(u16 *)(row + 0x5578) = reference;
                entry[13] = 0;
                stage_squad_compact_items(record);
                break;
            } else if (value == 2) {
                u8 *row = (u8 *)0x80190000 + member * 52;
                u32 next = *(u16 *)(row + 0x5578) + 300;
                u32 reference = *(u16 *)(row + 0x5576);
                *(u16 *)(row + 0x5578) = next;
                if ((u16)next > reference)
                    *(u16 *)(row + 0x5578) = reference;
                entry[13] = 0;
                stage_squad_compact_items(record);
                break;
            } else if (value == 3) {
                s32 slot;
                entry[13] = 0;
                stage_squad_compact_items(record);
                /*
                 * Group healing checks HP for each occupied slot. It does not retest
                 * the trigger ratio or petrification for recipients.
                 */
                for (slot = 0; slot < 5; ++slot) {
                    member = record->members[slot];
                    if (member != 0) {
                        if (member < 100) {
                            u8 *row = (u8 *)0x80190000 + member * 52;
                            u32 current = *(u16 *)(row + 0x5578);
                            if (current != 0) {
                                u32 reference = *(u16 *)(row + 0x5576);
                                u32 next = current + 150;
                                *(u16 *)(row + 0x5578) = next;
                                if ((u16)next > reference)
                                    *(u16 *)(row + 0x5578) = reference;
                            }
                        } else {
                            u16 *field = &D_8019532C[member];
                            u32 current = *field;
                            if (current != 0) {
                                u32 next = current + 150;
                                u32 reference;
                                *field = next;
                                /*
                                 * Soldier entry 99 supplies the common maximum.
                                 * Characters use their individual maximum instead.
                                 */
                                reference = D_8019532C[99];
                                if ((u16)next > reference)
                                    *field = reference;
                            }
                        }
                    }
                }
                break;
            }
        }
        if (index == count) {
            eligible = 0;
        } else {
            /*
             * All three healing items take the same optional path here, including the
             * first argument 1.
             */
            if ((g_map_unit_ptrs[source_word]->flags & 0x20) != 0) {
                stage_map_clear_all_unit_paths();
                func_00147FB8(1, source_word);
                func_0015DF10(19);
            }
        }
    }
    return eligible;
}

/*
 * Try to reduce fatigue in squad source_word. A living character at 70 or more triggers
 * the search. Return 1 when an item was spent and 0 otherwise. To tune recovery in camp
 * or at eligible sites, see stage_unit_tick_rest_recovery in
 * stage_unit_fatigue_and_recovery.c.
 */
s32 func_00124328(s32 source_word, s32 member)
{
    s32 eligible = 0;
    s32 amount;
    s32 index;
    s32 count;
    SquadRecord *record;

    if (member < 100) {
        u8 *row = (u8 *)0x80190000 + member * 52;
        if (*(u16 *)(row + 0x5578) != 0)
            /*
             * Fatigue is byte +0x32 of the scenario character row. Equality qualifies
             * here. Starting a site diversion for fatigue alone with selector 1 or 2
             * requires more than 75 in func_00124520.
             */
            eligible = row[0x5592] >= 70;
    }

    if (eligible != 0) {
        count = (u16)stage_map_calc_squad_item_capacity((u8)source_word);
        amount = 0;
        record = &g_squad_records[source_word];
        for (index = 0; index < count; ++index) {
            s32 value = record->items[index];
            /*
             * Use the first item 4 or 5 in slot order. The stronger reduction has no
             * separate priority.
             */
            if (value == 4)
                amount = 20;
            else if (value == 5)
                amount = 50;
            if (amount != 0) {
                s32 slot;
                /* Keep the two actual pointer uses in separate lifetimes. */
                {
                    u8 *clear_entry = (u8 *)record + index;
                    clear_entry[13] = 0;
                }
                stage_squad_compact_items(record);
                /*
                 * Apply the reduction to every living character in the squad, including
                 * those below 70. Skip empty slots and soldiers. There is no recipient
                 * status check.
                 */
                for (slot = 0; slot < 5; ++slot) {
                    /* The initial member is dead; reuse its word variable to
                     * retain the retail argument-register preference. */
                    member = record->members[slot];
                    if (member != 0) {
                        if (member < 100) {
                            u8 *row = (u8 *)0x80190000 + member * 52;
                            if (*(u16 *)(row + 0x5578) != 0) {
                                s32 before = row[0x5592];
                                /* Subtract 20 or 50 with a floor of zero. */
                                if (before >= amount)
                                    row[0x5592] = before - amount;
                                else
                                    row[0x5592] = 0;
                            }
                        }
                    }
                }
                break;
            }
        }
        if (index == count) {
            eligible = 0;
        } else {
            if ((g_map_unit_ptrs[source_word]->flags & 0x20) != 0) {
                stage_map_clear_all_unit_paths();
                func_00147FB8(4, source_word);
                func_0015DF10(19);
            }
        }
    }
    return eligible;
}

/* Define these after the functions so KMC loads the named doubles. */
static const f64 D_801EE610 = 0.0001;
static const f64 D_801EE618 = 0.0001;
static const f64 D_801EE620 = 0.0001;
static const f64 D_801EE628 = 0.0001;
static const f64 D_801EE630 = 0.0001;
