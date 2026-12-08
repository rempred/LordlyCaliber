#include "game/unit_cleanup.h"

#include "common/types.h"
#include "game/map_unit.h"
typedef float f32;
typedef double f64;
typedef struct Q7Unit Q7Unit;
#define FIELD(p, type, offset) (*(type *)((u8 *)(p) + (offset)))
extern f64 D_801EE780, D_801EE788, D_801EE790, D_801EE798, D_801EE7A0;
extern f64 D_801EE7A8, D_801EE7B0, D_801EE7B8, D_801EE7C0, D_801EE7C8;
extern f32 D_801F3A38;
extern s8 D_801F1039[];
extern u16 D_801F1042[];
extern u8 D_801F1052[];
extern f32 func_8009CFE0(f32, f32);
extern f32 func_00126770(Q7Unit *, Q7Unit *);

static __inline__ f32 wrap_once(f64 wide)
{
    f32 floor = 0.0f;
    f32 value = (f32)wide;
    if (value < floor)
        value += 1.0f;
    if (value >= 1.0f)
        value -= 1.0f;
    return value;
}

void func_00127154(s32 first_index, s32 second_index, s32 mode)
{
    MapUnit *unit = g_map_unit_ptrs[second_index];
    MapUnit *other = g_map_unit_ptrs[first_index];
    /* The real result/division/result phases share this working float.
     * Separate scalars change the native register choices. */
    f32 first, second, base, value;
    /* Reuse the actual divisor and fallback-conversion phases. */
    f64 double_work;
    s32 slot;

    if (unit->flags & 2)
        func_001072B8(unit);
    if (other->flags & 2)
        func_001072B8(other);
    unit->flags |= 0x1000;
    second = unit->pos[0] - other->pos[0];
    first = other->pos[2] - unit->pos[2];
    if (second == 0.0f) {
        if (0.0f < first)
            base = 0.25f;
        else if (first < 0.0f)
            base = 0.75f;
        else
            base = 0.0f;
    } else if (first == 0.0f) {
        if (0.0f < second)
            base = 0.0f;
        else if (second < 0.0f)
            base = 0.5f;
        else
            base = 0.0f;
    } else {
        base = (f32)((f64)func_8009CFE0(first, second) / (double_work = D_801EE780));
    }
    while (base < 0.0f)
        base += 1.0f;
    while (base >= 1.0f)
        base -= 1.0f;
    {
        f32 difference, scaled;
        f64 converted;
        difference = unit->angle - base;
        while (difference < 0.0f)
            difference += 1.0f;
        while (difference >= 1.0f)
            difference -= 1.0f;
        converted = (f64)difference;
        /* Keep the single-step normalization in each real range arm.
         * A common inline call shares float constants across the lower loop
         * and changes the emitted instructions. */
        if (D_801EE788 < converted && converted < D_801EE790)
            value = wrap_once(D_801EE798 - converted);
        else {
            double_work = (f64)difference;
            value = wrap_once(D_801EE7A0 - double_work);
        }
        value += base;
        while (value < 0.0f)
            value += 1.0f;
        while (value >= 1.0f)
            value -= 1.0f;
        scaled = D_801F3A38 * 1.5f;
        unit->floats_ac[0] = value;
        unit->bytes_b4[0] = first_index;
        unit->floats_ac[1] = scaled;
    }
    if ((other->flags & 0xC0) == 0x40)
        unit->floats_ac[0] = func_00126770((Q7Unit *)other, (Q7Unit *)unit);
    for (slot = 0; slot < 8; ++slot) {
        if (D_801F1039[slot] == unit->squad_index)
            break;
    }
    if (slot != 8) {
        D_801F1039[slot] = -1;
        D_801F1042[slot] = 0xFFFF;
        D_801F1052[slot] = 0;
    }
    if (mode) {
        f32 difference, scaled;
        other->flags |= 0x1000;
        value = unit->floats_ac[1];
        value /= 2.0f;
        base = (f32)((f64)base - D_801EE7A8);
        unit->floats_ac[1] = value;
        while (base < 0.0f)
            base += 1.0f;
        while (base >= 1.0f)
            base -= 1.0f;
        difference = other->angle - base;
        if (difference < 0.0f)
            difference += 1.0f;
        if (D_801EE7B0 < (f64)difference && (f64)difference < D_801EE7B8) {
            value = (f32)(D_801EE7C0 - (f64)difference);
            while (value < 0.0f)
                value += 1.0f;
            while (value >= 1.0f)
                value -= 1.0f;
        } else {
            value = (f32)(D_801EE7C8 - (f64)difference);
        }
        value += base;
        while (value < 0.0f)
            value += 1.0f;
        while (value >= 1.0f)
            value -= 1.0f;
        other->floats_ac[0] = value;
        scaled = unit->floats_ac[1];
        other->bytes_b4[0] = second_index;
        other->floats_ac[1] = scaled;
        if ((unit->flags & 0xC0) == 0x40)
            other->floats_ac[0] = func_00126770((Q7Unit *)unit, (Q7Unit *)other);
        for (slot = 0; slot < 8; ++slot) {
            if (D_801F1039[slot] == other->squad_index)
                break;
        }
        if (slot != 8) {
            D_801F1039[slot] = -1;
            D_801F1042[slot] = 0xFFFF;
            D_801F1052[slot] = 0;
        }
    }
}
