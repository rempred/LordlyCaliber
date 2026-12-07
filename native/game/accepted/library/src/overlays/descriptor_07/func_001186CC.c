#include "common/types.h"
typedef struct {
    u32 flags;
    u8 index, pad05[3];
    float x, y, z;
    s32 cell;
    float angle;
    u8 pad1c[4], field20, pad21[0x4f];
    s32 kind, location;
} Unit;
typedef struct { u8 index, flags; u8 pad[2]; float angle, distance; } Side;
typedef struct { u8 flags, terrain, hour, pad; Side first, second; } Clash;

extern Unit *D_801F0CB0[], *D_801F0D28;
extern Clash D_801976D8;
extern u8 D_80193670, D_801976E9, D_801976DD, D_800E7AC3;
extern u16 D_80196A2C, D_801F36D8[][32];
extern double D_801EE3B8, D_801EE3C0;
extern int func_0013A268(float, float), func_801DD208(void);
extern int func_0012E12C(void *, float *);
extern float func_0002d3e0(float, float);
extern void func_80093380(void *, u32);

#define SET_ANGLE(side, other, current, divisor) do { \
    float dx = (other)->x - (current)->x; \
    float dz = -((other)->z - (current)->z); \
    float heading; \
    if (dx == 0.0f) heading = dz >= 0.0f ? 0.25f : 0.75f; \
    else if (dz == 0.0f) heading = dx >= 0.0f ? 0.0f : 0.5f; \
    else heading = func_0002d3e0(dz, dx) / (divisor); \
    heading -= (current)->angle; \
    if (heading < 0.0f) { \
        do { heading += 1.0f; } while (heading < 0.0f); \
    } \
    while (heading >= 1.0f) heading -= 1.0f; \
    (side)->angle = heading; \
} while (0)

#define WRITE_DISTANCE_FLAGS(side, current) \
    if (func_0012E12C(current, &distance)) { \
        (side)->flags |= 1; \
        (side)->distance = distance; \
    } else { \
        (side)->distance = 0.0f; \
        (side)->flags &= ~1; \
    } \
    if ((current)->flags & 0x20000) (side)->flags |= 2; \
    else (side)->flags &= ~2;

#define SET_FLAGS(side, current) do { \
    WRITE_DISTANCE_FLAGS(side, current); \
    { \
        u8 flags; \
        if ((current)->flags & 0x1000) flags = (side)->flags | 4; \
        else flags = (side)->flags & ~4; \
        (side)->flags = flags; \
    } \
} while (0)
#define SECOND_FLAGS(side, current) do { \
    WRITE_DISTANCE_FLAGS(side, current); \
    if (!((current)->flags & 0x1000)) (side)->flags &= ~4; \
    else (side)->flags |= 4; \
} while (0)

static inline void mark_second(Unit *unit)
{
    u32 flags = unit->flags;
    flags |= 0x01000000;
    flags |= 0x80000000;
    unit->flags = flags;
}

void func_001186CC(s32 first_index, s32 second_index)
{
    float distance;
    u8 use_second;
    int special;
    Unit *second, *first;
    Clash *clash;
    Side *first_side, *second_side;
    u8 *map;
    u16 *terrain_row;
    u8 tile;
    u32 tile_index;
    int location, missing;
    u32 selector;

    second = D_801F0D28;
    special = second_index >= 256;
    first = D_801F0CB0[first_index];
    use_second = 0;
    missing = -1;
    if (!special) {
        second = D_801F0CB0[second_index];
        location = first->location;
        /* Retail prepares the location comparison even though both arms set the same flags. */
        if (location == missing) mark_second(second);
        else mark_second(second);
        if (location != missing) location = first->location;
    }
    if (first->index >= 30) first->flags |= 0x1000000;
    clash = &D_801976D8;
    first_side = &clash->first;
    second_side = &clash->second;
    clash->flags = 1;
    if (special) clash->flags |= 0x40;
    selector = (u32)&D_800E7AC3;
    selector -= (s32)*(u8 *)selector * -4;
    map = *(u8 **)(selector - 0x33);
    terrain_row = D_801F36D8[first->kind];
    if (!special) {
        if (!(second->flags & 2) || !second->field20) {
            tile = map[second->cell];
            D_801976E9 |= 8;
            use_second = 1;
        } else if (!(first->flags & 2) || !first->field20) {
            tile = map[first->cell];
            D_801976DD |= 8;
        } else {
            tile = map[second->cell];
            use_second = 1;
        }
    } else tile = map[first->cell];
    do { do { tile_index = tile; } while (0); } while (0);
    if (terrain_row[tile_index] != 0xffff) {
        if (func_0013A268(first->x, first->z)) clash->terrain = 100;
        else if (use_second) {
            if (second->location == -1) {
                if (tile_index != 15 && tile_index != 19) do { do { clash->terrain = tile; } while (0); } while (0);
                else clash->terrain = func_801DD208() ? 11 : 3;
            } else {
                clash->terrain = second->location | 128;
            }
        } else {
            if (first->location == -1) {
                if (tile_index != 15 && tile_index != 19) clash->terrain = tile;
                else clash->terrain = func_801DD208() ? 11 : 3;
            } else {
                clash->terrain = first->location | 128;
            }
        }
    } else {
        clash->terrain = func_801DD208() ? 11 : 3;
    }
    clash->hour = D_80196A2C;
    if (!special) {
        second_side->index = second_index;
        SET_ANGLE(second_side, first, second, D_801EE3B8);
        SECOND_FLAGS(second_side, second);
    } else {
        second_side->index = second_index;
    }
    first_side->index = first_index;
    if (!special) {
        SET_ANGLE(first_side, second, first, D_801EE3C0);
    } else {
        first_side->angle = 0;
    }
    SET_FLAGS(first_side, first);
    func_80093380(&D_80193670, 4);
}
