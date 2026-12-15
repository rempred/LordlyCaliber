/*
 * Convert a pending arrival into a site request for the first eligible site
 * within a quarter of the map radius. The other entry points test stage IDs,
 * numeric selectors and player squad indices.
 */
#include "game/stage_map_site.h"
#include "game/stage_site.h"
#include "game/map_unit.h"
#include "game/unit_record_lookup.h"

typedef float f32;
typedef double f64;
typedef struct RuntimeUnit RuntimeUnit;

extern s32 D_801F1070;
extern u8 D_8018F481;
extern f32 D_801F3A38;
extern const f64 D_801EEA38;
s32 func_00131984(void);

void func_00131828(RuntimeUnit *unit)
{
    MapUnit *map_unit = (MapUnit *)unit;

    if (map_unit->word_78 & 1) {
        s32 index = 0;

        if (index < D_801F1070) {
            f64 scale = D_801EEA38;
            u32 clearMask = ~1U;
            do {
                if (!func_00131984() &&
                    !(g_stage_site_records[index].flags & 2)) {
                    f32 point[3];
                    f32 dx, dz;
                    f64 range;
                    func_0012EA80(index, point);
                    range = (f64)D_801F3A38 * scale;
                    dx = map_unit->pos[0] - point[0];
                    dz = map_unit->pos[2] - point[2];
                    if ((f64)(dx * dx + dz * dz) < range * range) {
                        map_unit->words_7c[0] = index;
                        map_unit->word_78 =
                            (map_unit->word_78 & clearMask) | 0x40;
                        return;
                    }
                }
                index++;
            } while (index < D_801F1070);
        }
    }
}

/* These three numeric switches reproduce the complete observed dispatch
 * domains. They do not establish names for the global selector or its cases. */
s32 func_00131948(void)
{
    s32 result = 0;
    switch (D_8018F481) {
    case 26: case 27: case 28: case 29:
    case 42: case 43: case 44:
    case 57: case 58:
        result = 1;
        break;
    case 30: case 31: case 32: case 33: case 34: case 35:
    case 36: case 37: case 38: case 39: case 40: case 41:
    case 45: case 46: case 47: case 48: case 49: case 50:
    case 51: case 52: case 53: case 54: case 55: case 56:
    default:
        break;
    }
    return result;
}

s32 func_00131984(void)
{
    s32 result = 0;
    switch (D_8018F481) {
    case 39: case 47: case 48: case 51: case 60: case 61:
        result = 1;
        break;
    case 40: case 41: case 42: case 43: case 44: case 45: case 46:
    case 49: case 50: case 52: case 53: case 54: case 55:
    case 56: case 57: case 58: case 59:
    default:
        break;
    }
    return result;
}

s32 func_001319C0(u32 selector)
{
    s32 result = 0;
    switch (selector) {
    case 0: case 2: case 8: case 16: case 17: case 18: case 19: case 23:
        result = 1;
        break;
    case 1: case 3: case 4: case 5: case 6: case 7: case 9:
    case 10: case 11: case 12: case 13: case 14: case 15:
    case 20: case 21: case 22:
    default:
        break;
    }
    return result;
}

s32 func_001319F0(void *unit)
{
    s32 result = 0;
    MapUnit *map_unit = unit;
    u32 input = map_unit->flags;

    input &= MAP_UNIT_FLAG_PLAYER;
    if (input != 0) {
        input = map_unit->squad_index;
        /* These are the observed unsigned comparison and inversion phases. */
        result = (u8)input < 30;
        result ^= 1;
    }
    return result;
}
