/*
 * Reserve a region timer slot for a squad and its current tile code.
 * Set the timer to 300 or 600, clear the route and update the unit's facing.
 */
#include "game/stage_map_region_timer.h"

typedef float f32;
typedef double f64;

extern s8 D_801F1038[];
extern s16 D_801F1040[];
extern u8 D_801F1051[];
extern u8 *D_801F361C;
extern MapUnit *D_801F0D28[];
extern const f64 D_801F0510;
extern f32 func_0002d3e0(f32, f32);

static inline void set_region_timer(MapUnit *unit, s32 slot_and_mode)
{
    u8 slot = slot_and_mode & 0xF;
    s32 mode = slot_and_mode & 0xF0;
    u8 tile;
    u32 flags;
    MapUnit *other;
    f32 delta_z, delta_x, angle;

    if (D_801F1038[slot] != -1) {
        return;
    }

    tile = D_801F361C[unit->map_cell];
    D_801F1038[slot] = unit->squad_index;
    /* Keep separate stores: one conditional RHS makes KMC construct
     * a full table pointer early and adds an instruction. */
    if (mode) {
        D_801F1040[slot] = 600;
    } else {
        D_801F1040[slot] = 300;
    }
    D_801F1051[slot] = tile;

    flags = unit->flags;
    unit->word_24 = 0;
    unit->field_20 = 0;
    unit->flags = (flags | 2) & ~MAP_UNIT_FLAG_HAS_DEST;

    other = D_801F0D28[0];
    delta_z = other->pos[2] - unit->pos[2];
    delta_x = other->pos[0] - unit->pos[0];
    /* Divide in double precision, then round before the float updates. */
    angle = (f32)((f64)func_0002d3e0(delta_z, delta_x) / D_801F0510);
    if (mode == 0) {
        angle += 0.5f;
    }
    while (angle < 0.0f) {
        angle += 1.0f;
    }
    while (angle >= 1.0f) {
        angle -= 1.0f;
    }
    unit->target_angle = angle;
}

void func_0013A3D8(MapUnit *unit, s32 slot_and_mode)
{
    set_region_timer(unit, slot_and_mode);
}
