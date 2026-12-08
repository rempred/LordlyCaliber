#include "common/types.h"
#include "game/battle_clash.h"
#include "game/map_unit.h"

extern MapUnit *D_801F0D28;
extern u8 D_80193670;
extern u8 D_801976E9;
extern u8 D_801976DD;
extern u8 D_800E7AC3;
extern u16 g_stage_clock_hour;
extern u16 D_801F36D8[][32];
extern double D_801EE3B8;
extern double D_801EE3C0;

extern int func_0013A268(float, float);
extern int func_801DD208(void);
extern float func_0002d3e0(float, float);
extern void func_80093380(void *, u32);

static inline void set_clash_side_angle(BattleSideSource *side, MapUnit *other, MapUnit *current, const double *divisor)
{
    float dx = other->pos[0] - current->pos[0];
    float dz = -(other->pos[2] - current->pos[2]);
    float heading;

    if (dx == 0.0f) {
        heading = dz >= 0.0f ? 0.25f : 0.75f;
    } else if (dz == 0.0f) {
        heading = dx >= 0.0f ? 0.0f : 0.5f;
    } else {
        heading = func_0002d3e0(dz, dx) / *divisor;
    }
    heading -= current->angle;
    if (heading < 0.0f) {
        do {
            heading += 1.0f;
        } while (heading < 0.0f);
    }
    while (heading >= 1.0f) {
        heading -= 1.0f;
    }
    side->angle = heading;
}

static inline void set_clash_side_flags(BattleSideSource *side, MapUnit *current, float *distance_buf)
{
    if (stage_check_active_legion_support(current, distance_buf)) {
        side->flags |= 1;
        side->distance = *distance_buf;
    } else {
        side->distance = 0.0f;
        side->flags &= ~1;
    }
    if (current->flags & MAP_UNIT_FLAG_CLASH_ALT) {
        side->flags |= 2;
    } else {
        side->flags &= ~2;
    }
    if (current->flags & MAP_UNIT_FLAG_NO_DORMANT) {
        side->flags |= 4;
    } else {
        side->flags &= ~4;
    }
}

static inline void mark_second_unit(MapUnit *unit)
{
    u32 flags = unit->flags;

    flags |= MAP_UNIT_FLAG_CLASH_MARK_LO;
    flags |= MAP_UNIT_FLAG_CLASH_MARK_HI;
    unit->flags = flags;
}

void stage_prepare_battle_clash(s32 first_index, s32 second_index)
{
    float distance;
    u8 use_second;
    int special;
    MapUnit *second;
    MapUnit *first;
    BattleClashDescriptor *clash;
    BattleSideSource *first_side;
    BattleSideSource *second_side;
    u8 *map;
    u16 *terrain_row;
    u8 tile;
    u32 tile_index;
    int location;
    int missing;
    u8 *terrain_selector;

    second = D_801F0D28;
    special = second_index >= 256;
    first = g_map_unit_ptrs[first_index];
    use_second = 0;
    missing = -1;
    if (!special) {
        second = g_map_unit_ptrs[second_index];
        location = first->location;
        /* Retail prepares the location comparison even though both arms set the same flags. */
        if (location == missing) {
            mark_second_unit(second);
        } else {
            mark_second_unit(second);
        }
        if (location != missing) {
            location = first->location;
        }
    }
    if (first->squad_index >= 30) {
        first->flags |= MAP_UNIT_FLAG_CLASH_MARK_LO;
    }

    clash = &g_battle_clash_descriptor;
    first_side = &clash->side0;
    second_side = &clash->side1;
    clash->flags = 1;
    if (special) {
        clash->flags |= 0x40;
    }

    /* Retail indexes the 4-byte map pointer table at (&D_800E7AC3 - 0x33) via D_800E7AC3. */
    terrain_selector = &D_800E7AC3;
    terrain_selector -= (s32)*terrain_selector * -4;
    map = *(u8 **)(terrain_selector - 0x33);
    terrain_row = D_801F36D8[first->unit_kind];
    if (!special) {
        if (!(second->flags & 2) || !second->field_20) {
            tile = map[second->map_cell];
            D_801976E9 |= 8;
            use_second = 1;
        } else if (!(first->flags & 2) || !first->field_20) {
            tile = map[first->map_cell];
            D_801976DD |= 8;
        } else {
            tile = map[second->map_cell];
            use_second = 1;
        }
    } else {
        tile = map[first->map_cell];
    }

    tile_index = tile;
    if (terrain_row[tile_index] != 0xffff) {
        if (func_0013A268(first->pos[0], first->pos[2])) {
            clash->terrain = 100;
        } else if (use_second) {
            if (second->location == -1) {
                if (tile_index != 15 && tile_index != 19) {
                    clash->terrain = tile;
                } else {
                    clash->terrain = func_801DD208() ? 11 : 3;
                }
            } else {
                clash->terrain = second->location | 128;
            }
        } else {
            if (first->location == -1) {
                if (tile_index != 15 && tile_index != 19) {
                    clash->terrain = tile;
                } else {
                    clash->terrain = func_801DD208() ? 11 : 3;
                }
            } else {
                clash->terrain = first->location | 128;
            }
        }
    } else {
        clash->terrain = func_801DD208() ? 11 : 3;
    }

    clash->hour = g_stage_clock_hour;
    if (!special) {
        second_side->squad_index = second_index;
        set_clash_side_angle(second_side, first, second, &D_801EE3B8);
        set_clash_side_flags(second_side, second, &distance);
    } else {
        second_side->squad_index = second_index;
    }
    first_side->squad_index = first_index;
    if (!special) {
        set_clash_side_angle(first_side, second, first, &D_801EE3C0);
    } else {
        first_side->angle = 0;
    }
    set_clash_side_flags(first_side, first, &distance);
    func_80093380(&D_80193670, 4);
}
