#ifndef GAME_STAGE_MAP_PARAMETERS_H
#define GAME_STAGE_MAP_PARAMETERS_H

#include "common/types.h"

typedef struct {
    u8 prefix[3];
    u8 faction[2];
    u8 site_descriptor;
    u8 resource_index;
    u8 sound_index;
    u8 encounter_index;
    u8 field09;
    u16 base_value;
} StageMapParameters;

extern StageMapParameters D_801E7E10[];

typedef struct {
    u8 roster_value0, roster_value1;
    u8 eset_node_id, field03;
    u8 x_fraction, z_fraction;
    u8 direction, field07;
} StageMapSpawn;

extern StageMapSpawn D_801E8580[];

#endif
