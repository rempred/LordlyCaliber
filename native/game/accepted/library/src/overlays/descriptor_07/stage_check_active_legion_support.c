#include "game/unit_record_lookup.h"
#include "common/types.h"
#include "game/army_records.h"
#include "game/map_unit.h"

extern double D_801EE898;
extern double D_801EE8A0;
extern double D_801EE8A8;
extern double D_801EE8B0;
extern int func_0012E950(int);
extern int map_unit_find_legion_slot(void *);
extern float func_00020bf0(float), sinf(float), hypotf(float, float);

static inline float unit_distance_xz(MapUnit *first, MapUnit *second)
{
    return hypotf(first->pos[0] - second->pos[0], first->pos[2] - second->pos[2]);
}

int stage_check_active_legion_support(MapUnit *unit, float *separation)
{
    float angle;
    float x;
    float z;
    float offset_z;
    MapUnit *members[5];
    int slot;
    int i;
    LegionRecord *legion;

    if (!(unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER)) {
        return 0;
    }
    legion = &g_legion_records[func_0012E968(unit)];
    slot = map_unit_find_legion_slot(unit);
    for (i = 0; i < 5; i++) {
        u8 squad = legion->squads[i];

        if (squad == 255) {
            members[i] = 0;
        } else {
            members[i] = g_map_unit_ptrs[func_0012E950(squad)];
        }
    }
    if (members[0]->flags & 0xC000) {
        return 0;
    }
    if (unit->flags & MAP_UNIT_FLAG_NO_DORMANT) {
        return 0;
    }
    if (!legion->formation) {
        return 0;
    }

    switch (slot) {
    case 0:
        return 0;
    case 1:
    case 2:
        if (unit_distance_xz(members[0], unit) > 1.04f) {
            return 0;
        }
        if (slot == 1) {
            int pattern = legion->formation;

            if (pattern == 1) angle = 0.000f;
            else if (pattern == 5) angle = 0.125f;
            else if (pattern == 7) angle = 0.875f;
            else if (pattern == 8) angle = 0.125f;
            else if (pattern == 2) angle = 0.625f;
            else if (pattern == 3) angle = 0.875f;
            else if (pattern == 4) angle = 0.750f;
            else if (pattern == 6) angle = 0.875f;
            else angle = 0.0f;

            angle -= 0.25f - unit->angle;
            angle = (angle + angle) * D_801EE898;
            x = unit->pos[0] + func_00020bf0(angle) * 0.8f;
            offset_z = -(sinf(angle) * 0.8f);
            z = unit->pos[2];
            z += offset_z;
            *separation = hypotf(members[0]->pos[0] - x, members[0]->pos[2] - z) / 0.8f;
        } else {
            int pattern = legion->formation;

            if (pattern == 1) angle = 0.500f;
            else if (pattern == 5) angle = 0.375f;
            else if (pattern == 7) angle = 0.625f;
            else if (pattern == 8) angle = 0.375f;
            else if (pattern == 2) angle = 0.125f;
            else if (pattern == 3) angle = 0.375f;
            else if (pattern == 4) angle = 0.250f;
            else if (pattern == 6) angle = 0.625f;
            else angle = 0.0f;

            angle -= 0.25f - unit->angle;
            angle = (angle + angle) * D_801EE8A0;
            x = unit->pos[0] + func_00020bf0(angle) * 0.8f;
            offset_z = -(sinf(angle) * 0.8f);
            z = unit->pos[2];
            z += offset_z;
            *separation = hypotf(members[0]->pos[0] - x, members[0]->pos[2] - z) / 0.8f;
        }
        break;
    case 3:
        if (members[1]->flags & MAP_UNIT_FLAG_NO_DORMANT) {
            return 0;
        }
        if (unit_distance_xz(members[0], members[1]) > 1.04f) {
            return 0;
        }
        if (unit_distance_xz(unit, members[1]) > 1.04f) {
            return 0;
        }
        {
            int pattern = legion->formation;

            if (pattern == 1) angle = 0.000f;
            else if (pattern == 5) angle = 0.125f;
            else if (pattern == 7) angle = 0.875f;
            else if (pattern == 8) angle = 0.875f;
            else if (pattern == 2) angle = 0.625f;
            else if (pattern == 3) angle = 0.875f;
            else if (pattern == 4) angle = 0.750f;
            else if (pattern == 6) angle = 0.125f;
            else angle = 0.0f;

            angle -= 0.25f - unit->angle;
            angle = (angle + angle) * D_801EE8A8;
            x = unit->pos[0] + func_00020bf0(angle) * 0.8f;
            offset_z = -(sinf(angle) * 0.8f);
            z = unit->pos[2];
            z += offset_z;
            *separation = hypotf(members[1]->pos[0] - x, members[1]->pos[2] - z) / 0.8f;
        }
        break;
    case 4:
        if (members[2]->flags & MAP_UNIT_FLAG_NO_DORMANT) {
            return 0;
        }
        if (unit_distance_xz(members[0], members[2]) > 1.04f) {
            return 0;
        }
        if (unit_distance_xz(unit, members[2]) > 1.04f) {
            return 0;
        }
        {
            int pattern = legion->formation;

            if (pattern == 1) angle = 0.500f;
            else if (pattern == 5) angle = 0.375f;
            else if (pattern == 7) angle = 0.625f;
            else if (pattern == 8) angle = 0.625f;
            else if (pattern == 2) angle = 0.125f;
            else if (pattern == 3) angle = 0.375f;
            else if (pattern == 4) angle = 0.250f;
            else if (pattern == 6) angle = 0.375f;
            else angle = 0.0f;

            angle -= 0.25f - unit->angle;
            angle = (angle + angle) * D_801EE8B0;
            x = unit->pos[0] + func_00020bf0(angle) * 0.8f;
            offset_z = -(sinf(angle) * 0.8f);
            z = unit->pos[2];
            z += offset_z;
            *separation = hypotf(members[2]->pos[0] - x, members[2]->pos[2] - z) / 0.8f;
        }
        break;
    }
    return 1;
}
