#include "game/unit_record_lookup.h"
typedef unsigned char u8;
typedef unsigned int u32;
typedef struct { u32 flags; u8 pad[4]; float x, y, z, field14, angle; } Unit;
extern u8 D_801969B8[][11];
extern Unit *D_801F0CB0[];
extern double D_801EE898, D_801EE8A0, D_801EE8A8, D_801EE8B0;
extern int func_0012E950(int), func_0012E9F4(void *);
extern float func_00020bf0(float), sinf(float), hypotf(float, float);

static inline float distance(Unit *first, Unit *second)
{
    return hypotf(first->x - second->x, first->z - second->z);
}

/* The formation cases use separate stored conversion factors. */
#define MEASURE(parent, factor) do { \
    angle -= 0.25f - unit->angle; \
    angle = (angle + angle) * (factor); \
    x = unit->x + func_00020bf0(angle) * 0.8f; \
    offset_z = sinf(angle) * 0.8f; \
    offset_z = -offset_z; \
    z = unit->z; \
    z += offset_z; \
    *separation = hypotf((parent)->x - x, (parent)->z - z) / 0.8f; \
} while (0)

int func_0012E12C(void *record, float *separation)
{
    Unit *unit = record;
    float angle, x, z, offset_z;
    Unit *members[5];
    int slot, i;
    u8 *legion;
    if (!(unit->flags & 0x40)) return 0;
    legion = D_801969B8[func_0012E968(unit)];
    slot = func_0012E9F4(unit);
    for (i = 0; i < 5; i++) {
        u8 squad = (legion + i)[2];
        if (squad == 255) members[i] = 0;
        else members[i] = D_801F0CB0[func_0012E950(squad)];
    }
    if (members[0]->flags & 0xC000) return 0;
    if (unit->flags & 0x1000) return 0;
    if (!legion[8]) return 0;
    switch (slot) {
    case 0: return 0;
    case 1: case 2:
        if (distance(members[0], unit) > 1.04f) return 0;
        if (slot == 1) {
            int pattern = legion[8];
            if (pattern == 1) angle = 0.000f;
            else if (pattern == 5) angle = 0.125f;
            else if (pattern == 7) angle = 0.875f;
            else if (pattern == 8) angle = 0.125f;
            else if (pattern == 2) angle = 0.625f;
            else if (pattern == 3) angle = 0.875f;
            else if (pattern == 4) angle = 0.750f;
            else if (pattern == 6) angle = 0.875f;
            else angle = 0.0f;
            MEASURE(members[0], D_801EE898);
        } else {
            int pattern = legion[8];
            if (pattern == 1) angle = 0.500f;
            else if (pattern == 5) angle = 0.375f;
            else if (pattern == 7) angle = 0.625f;
            else if (pattern == 8) angle = 0.375f;
            else if (pattern == 2) angle = 0.125f;
            else if (pattern == 3) angle = 0.375f;
            else if (pattern == 4) angle = 0.250f;
            else if (pattern == 6) angle = 0.625f;
            else angle = 0.0f;
            MEASURE(members[0], D_801EE8A0);
        }
        break;
    case 3:
        if (members[1]->flags & 0x1000) return 0;
        if (distance(members[0], members[1]) > 1.04f) return 0;
        if (distance(unit, members[1]) > 1.04f) return 0;
        {
            int pattern = legion[8];
            if (pattern == 1) angle = 0.000f;
            else if (pattern == 5) angle = 0.125f;
            else if (pattern == 7) angle = 0.875f;
            else if (pattern == 8) angle = 0.875f;
            else if (pattern == 2) angle = 0.625f;
            else if (pattern == 3) angle = 0.875f;
            else if (pattern == 4) angle = 0.750f;
            else if (pattern == 6) angle = 0.125f;
            else angle = 0.0f;
            MEASURE(members[1], D_801EE8A8);
        }
        break;
    case 4:
        if (members[2]->flags & 0x1000) return 0;
        if (distance(members[0], members[2]) > 1.04f) return 0;
        if (distance(unit, members[2]) > 1.04f) return 0;
        {
            int pattern = legion[8];
            if (pattern == 1) angle = 0.500f;
            else if (pattern == 5) angle = 0.375f;
            else if (pattern == 7) angle = 0.625f;
            else if (pattern == 8) angle = 0.625f;
            else if (pattern == 2) angle = 0.125f;
            else if (pattern == 3) angle = 0.375f;
            else if (pattern == 4) angle = 0.250f;
            else if (pattern == 6) angle = 0.375f;
            else angle = 0.0f;
            MEASURE(members[2], D_801EE8B0);
        }
        break;
    }
    return 1;
}

