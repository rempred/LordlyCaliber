#ifndef OB64_GAME_STAGE_MAP_COMMAND_DATA_H
#define OB64_GAME_STAGE_MAP_COMMAND_DATA_H

#include "common/types.h"

typedef struct Q7Unit {
    u32 flags;
    u8 source_index, pad05[3];
    float x, y, z;
    s32 cell;
    float field18, field1C;
    u8 point_count, pad21[7];
    struct { float x, y, z; } points[3];
    u8 pad4C[0x28];
    s32 location;
    u32 flags78;
    u8 pad7C[3], field7F;
    s32 field80, field84;
    u8 pad88[8], field90, field91, field92;
    u8 pad93[0x22], fieldB5, padB6[10];
} Q7Unit;

typedef struct {
    u8 pad[28];
    u16 flags;
    u8 tail[6];
} MapLocation;

extern Q7Unit *g_map_unit_ptrs[];
extern MapLocation D_801951B0[];
extern s32 D_801F0DE8[];

#endif
