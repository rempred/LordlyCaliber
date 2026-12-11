#ifndef OB64_GAME_STAGE_MAP_COMMAND_DATA_H
#define OB64_GAME_STAGE_MAP_COMMAND_DATA_H

#include "common/types.h"
#include "game/map_unit.h"

typedef struct {
    u8 pad[28];
    u16 flags;
    u8 tail[6];
} MapLocation;

extern MapLocation D_801951B0[];
extern s32 D_801F0DE8[];

#endif
