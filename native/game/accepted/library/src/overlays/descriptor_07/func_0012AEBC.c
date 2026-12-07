#include "game/unit_record_lookup.h"
typedef unsigned char u8;
typedef unsigned int u32;
typedef float f32;
typedef double f64;
typedef struct { u32 flags; u8 pad[4]; f32 x, y, z, field14, angle; } Unit;
typedef struct { u8 reference; u8 pad[3]; f32 forward, sideways; } Offset;
extern f32 func_00020bf0(f32), sinf(f32), hypotf(f32, f32);
extern int func_0012E950(int);
extern Offset D_801EACE0[][5];
extern Unit *D_801F0CB0[];
extern u8 D_801969B8[][11];
extern f64 D_801EE830;

static inline f32 member_angle(Unit *unit, f64 factor)
{
    return (unit->angle + unit->angle) * factor;
}

f32 func_0012AEBC(Unit *unit)
{
    int indices[5];
    u8 members[5];
    int slot, position = 0;
    u8 *group, *member_row;
    Offset *entry;
    Unit *reference;
    f64 factor;
    f32 x, z, weight;
    if (!(unit->flags & 0x40)) return 0.0f;
    if (unit->flags & 0x80) return 0.0f;
    group = D_801969B8[func_0012E968(unit)];
    member_row = members;
    switch (group[8]) {
    case 1: case 2: case 3: case 4: case 5: case 6: case 7: case 8:
        members[0] = group[2];
        members[1] = group[3];
        members[2] = group[4];
        members[3] = group[5];
        members[4] = group[6];
        break;
    case 0:
        members[0] = group[2];
        members[2] = group[4];
        if (members[2] == 255) {
            u8 second = group[3];
            members[1] = 255;
            members[2] = second;
        } else members[1] = group[3];
        members[3] = group[5];
        if (members[3] == 255) {
            members[3] = group[6];
            member_row[4] = 255;
        } else members[4] = group[6];
        break;
    }
    for (slot = 0; slot < 5; slot++) {
        if (members[slot] == 255) indices[slot] = -1;
        else {
            indices[slot] = func_0012E950(members[slot]);
            if (unit == D_801F0CB0[indices[slot]]) position = slot;
        }
    }
    entry = &D_801EACE0[group[8]][position];
    reference = D_801F0CB0[indices[entry->reference]];
    factor = D_801EE830;
    weight = entry->forward * 0.8f;
    z = 0.0f;
    x = func_00020bf0(member_angle(reference, factor)) * weight + z;
    z -= sinf(member_angle(reference, factor)) * weight;
    weight = entry->sideways * 0.8f;
    x -= sinf(member_angle(reference, factor)) * weight;
    z -= func_00020bf0(member_angle(reference, factor)) * weight;
    return hypotf(reference->x + x - unit->x, reference->z + z - unit->z) / 0.8f;
}

