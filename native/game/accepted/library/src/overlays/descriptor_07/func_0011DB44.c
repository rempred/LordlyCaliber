#include "game/stage_map_draw.h"
#include "game/stage_map_selection.h"
#include "common/types.h"

typedef struct {
    u32 flags;
    u8 pad04[4];
    float x, y, z;
    u8 pad14[12], count, pad21[7];
    float points[3][3];
    u8 pad4c[0x28];
    int location;
    u8 pad78[8];
    int target;
    u8 pad84[0x39], terrain[3];
} MapUnit;

extern MapUnit *D_801F0CB0[];
extern int D_801F0DE0, D_801F0DE8, D_801F3658, D_801F36C4[];
extern u8 D_801F365D, D_801F3600, D_801F105E, D_801969BA[][11];
extern u8 D_80213780[], D_80213781, D_80213782;
extern u8 D_800E7AC2[], D_800E7AC3;

typedef struct {
    float min_x, min_z, max_x, max_z;
} MapBounds;
extern MapBounds D_801F0D98;
extern void *D_8018F58C;
int func_0012E950(int);
int func_00108818(float, float, int);
int func_801DD280(u32);

typedef struct { s32 slot; } MapSelection;
extern MapSelection D_801F0E00;
#define MAP_SELECTED_SLOT_ADDRESS ((s32 *)0x801F0E00u)

#define UNIT_ID(arg) D_801969BA[(arg) & 0x7F][0]
#define SELECT_UNIT(id) D_801F0CB0[func_0012E950(id)]
#define PROJECT(scale) { \
    row = z; \
    column = x; \
    row -= D_801F0D98.min_z; \
    row *= scale; \
    row /= D_801F0D98.max_z - D_801F0D98.min_z; \
    column -= D_801F0D98.min_x; \
    column *= scale; \
    column /= D_801F0D98.max_x - D_801F0D98.min_x; \
}
#define CELL_INDEX(bits) (((u32)(s32)row << (bits)) + (s32)column)
#define POSITION_CAMERA(unit) func_0010D484((unit)->x, (unit)->y, (unit)->z, D_8018F58C, 25)

void func_0011DB44(s32 *pending)
{
    MapUnit *unit, *other;
    u8 *request;
    float position[3];
    float x, y, z, row, column;
    u8 *indices;
    u32 first, second;
    u8 **layers, *primary, *alternate, *cell, *unit_cell;
    u32 point_offset;
    s32 slot;
    u8 id;
    int terrain;

    request = D_80213780;
    if (!request[0])
        return;
    D_801F0DE0 = 1;
    D_801F0DE8 = 1;
    *pending = 0;
    switch (D_80213781) {
    case 0:
        slot = func_0012E950(D_80213782);
        unit = D_801F0CB0[slot];
        D_801F0E00.slot = slot;
        x = unit->x;
        y = unit->y;
        z = unit->z;
        break;
    case 1:
        func_0012EA80(D_80213782, position);
        x = position[0];
        y = position[1];
        z = position[2];
        D_801F0E00.slot = -1;
        break;
    case 2:
        slot = func_0012E950(UNIT_ID(D_80213782));
        unit = D_801F0CB0[slot];
        D_801F0E00.slot = slot;
        x = unit->x;
        y = unit->y;
        z = unit->z;
        break;
    default:
        D_801F365D &= ~1;
        if (D_801F0CB0[D_801F3658]->count == 3)
            D_801F0DE8 = 3;
        return;
    }
    unit = D_801F0CB0[D_801F3658];
    if (func_00108818(x, z, D_801F3658) >= 0 && unit->count < 3 &&
        (unit->flags & 0x204) != 4) {
        PROJECT(64.0f);
        indices = D_800E7AC2;
        first = *indices;
        second = D_800E7AC3;
        indices = (u8 *)((u32)indices - 0x32);
        layers = (u8 **)indices;
        primary = layers[first];
        alternate = layers[second];
        D_801F36C4[unit->count] = CELL_INDEX(6);
        point_offset = unit->count * 12;
        *(float *)((u32)unit + point_offset + 0x28) = x;
        point_offset = unit->count * 12;
        *(float *)((u32)unit + point_offset + 0x2C) = y;
        point_offset = unit->count * 12;
        *(float *)((u32)unit + point_offset + 0x30) = z;
        terrain = *MAP_SELECTED_SLOT_ADDRESS;
        if (terrain >= 0) {
            int use_location_flag = 0;
            MapUnit *selected_unit;
            other = D_801F0CB0[terrain];
            if (!(other->flags & 8)) {
                int use_location = 0;
                selected_unit = other;
                if (D_801F105E == 1) {
                    unit->flags = (unit->flags | 4) & ~0x200;
                    terrain += 0x40;
                    unit->target = D_801F0E00.slot;
                } else {
                    float column, row;
                    PROJECT(256.0f);
                    cell = primary + CELL_INDEX(8);
                    terrain = func_801DD280(*cell) ? alternate[D_801F36C4[unit->count]] : *cell;
                    if (selected_unit->location != -1) {
                        terrain = 15;
                        if (!D_801F105E) {
                            terrain = selected_unit->location - 0x80;
                            use_location = 1;
                        }
                    }
                    if (use_location)
                        unit->flags = (unit->flags & ~4) | 0x200;
                }
                unit->terrain[unit->count] = terrain;
            } else {
                float column, row;
                selected_unit = other;
                PROJECT(256.0f);
                unit_cell = primary + CELL_INDEX(8);
                unit->terrain[unit->count] = func_801DD280(*unit_cell)
                    ? alternate[D_801F36C4[unit->count]] : *unit_cell;
                if (selected_unit->location != -1) {
                    terrain = 15;
                    if (!D_801F105E) {
                        terrain = selected_unit->location - 0x80;
                        use_location_flag = 1;
                    }
                    unit->terrain[unit->count] = terrain;
                }
                unit->flags &= ~4;
                unit->flags &= ~0x200;
                if (use_location_flag)
                    unit->flags |= 0x200;
            }
        } else {
            terrain = 15;
            if (!D_801F105E)
                terrain = request[2] - 0x80;
            unit->terrain[unit->count] = terrain;
            unit->flags = (unit->flags & ~4) | 0x200;
        }
        unit->count++;
        D_801F0DE0 = 1;
        D_801F0DE8 = 1;
        D_801F3600 = 1;
        D_801F365D &= ~1;
    } else {
        D_801F0DE0 = 1;
        D_801F0DE8 = 3;
        D_801F365D &= ~1;
    }
    switch (request[1]) {
    case 0:
        id = request[2];
        goto position_unit_camera;
    case 1:
        func_0012EA80(request[2], position);
        func_0010D484(position[0], position[1], position[2], D_8018F58C, 25);
        break;
    case 2:
        id = UNIT_ID(request[2]);
position_unit_camera:
        unit = SELECT_UNIT(id);
        POSITION_CAMERA(unit);
        break;
    }
}
