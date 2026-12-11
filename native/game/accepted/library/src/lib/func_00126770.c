#include "game/army_records.h"
#include "game/map_unit.h"
#include "game/unit_record_lookup.h"

typedef float f32;
typedef struct RuntimeUnit RuntimeUnit;
#define FIELD(object, type, offset) (*(type *)((u8 *)(object) + (offset)))
extern s32 map_unit_find_legion_slot(void *unit);
extern s32 func_0012E950(s32 index);

/* Keep the original eleven-byte group stride and unchecked row/member
 * results. The native switch table covers selectors 1 through 8.
 *
 * The working floats are shared across cases to preserve GCC 2.7 allocation.
 * The first three cases keep a named zero comparison boundary; case 4 has
 * its own leader value. Once the heading is formed, base/difference hold
 * the actual zero boundary and unit increment for lower normalization. */
f32 func_00126770(RuntimeUnit *first, RuntimeUnit *unit)
{
    f32 base, leaderHeading, difference, result, normalizationFloor;
    s32 row = func_0012E968(first);
    s32 member = map_unit_find_legion_slot(first);
    LegionRecord *group = &g_legion_records[row];
    MapUnit *leader = g_map_unit_ptrs[func_0012E950(group->squads[0])];
    if (leader->flags & 0xC000)
        return FIELD(unit, f32, 0xAC);
    switch (group->formation) {
    case 1:
    case 7:
    case 8:
    {
        if (FIELD(unit, u32, 0) & 2)
            base = FIELD(unit, f32, 0x18);
        else
            base = leader->angle - 0.5f;
        normalizationFloor = 0.0f;
        if (base < normalizationFloor)
            base += 1.0f;
        leaderHeading = leader->angle;
        difference = base - leaderHeading;
        if (difference < normalizationFloor)
            difference += 1.0f;
        difference -= 0.5f;
        if (difference < normalizationFloor)
            difference += 1.0f;
        base = 1.0f;
        result = base - difference + leaderHeading;
        if (result < normalizationFloor) {
            difference = 1.0f;
            base = normalizationFloor;
            do {
                result += difference;
            } while (result < base);
        }
        while (1.0f <= result)
            result -= 1.0f;
        return result;
    }
    case 2:
minusEighth:
    {
        if (FIELD(unit, u32, 0) & 2)
            base = FIELD(unit, f32, 0x18);
        else
            base = leader->angle - 0.5f;
        normalizationFloor = 0.0f;
        if (base < normalizationFloor)
            base += 1.0f;
        leaderHeading = leader->angle;
        difference = base - leaderHeading;
        if (difference < normalizationFloor)
            difference += 1.0f;
        difference -= 0.5f;
        if (difference < normalizationFloor)
            difference += 1.0f;
        base = 0.125f;
        base = difference - base;
        result = 1.125f - base + leaderHeading;
        if (result < normalizationFloor) {
            difference = 1.0f;
            base = normalizationFloor;
            do {
                result += difference;
            } while (result < base);
        }
        while (1.0f <= result)
            result -= 1.0f;
        return result;
    }
    case 3:
plusEighth:
    {
        if (FIELD(unit, u32, 0) & 2)
            base = FIELD(unit, f32, 0x18);
        else
            base = leader->angle - 0.5f;
        normalizationFloor = 0.0f;
        if (base < normalizationFloor)
            base += 1.0f;
        leaderHeading = leader->angle;
        difference = base - leaderHeading;
        if (difference < normalizationFloor)
            difference += 1.0f;
        difference -= 0.5f;
        if (difference < normalizationFloor)
            difference += 1.0f;
        base = 0.125f;
        base = difference + base;
        result = 0.875f - base + leaderHeading;
        if (result < normalizationFloor) {
            difference = 1.0f;
            base = normalizationFloor;
            do {
                result += difference;
            } while (result < base);
        }
        while (1.0f <= result)
            result -= 1.0f;
        return result;
    }
    case 4:
    {
        f32 quarterLeaderHeading;
        if (FIELD(unit, u32, 0) & 2)
            base = FIELD(unit, f32, 0x18);
        else
            base = leader->angle - 0.25f;
        if (base < 0.0f)
            base += 1.0f;
        quarterLeaderHeading = leader->angle;
        difference = base - quarterLeaderHeading;
        if (difference < 0.0f)
            difference += 1.0f;
        base = 1.0f;
        result = base - difference + quarterLeaderHeading;
        if (result < 0.0f) {
            difference = 1.0f;
            base = 0.0f;
            do {
                result += difference;
            } while (result < base);
        }
        while (1.0f <= result)
            result -= 1.0f;
        return result;
    }
    case 5:
    case 6:
        if ((member == 1) | (member == 3))
            goto minusEighth;
        goto plusEighth;
    default:
        if ((member == 1) | (member == 3))
            goto plusEighth;
        goto minusEighth;
    }
}
