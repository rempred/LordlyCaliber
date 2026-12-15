#ifndef OB64_GAME_STAGE_MAP_RESOURCES_H
#define OB64_GAME_STAGE_MAP_RESOURCES_H

#include "common/types.h"

typedef struct {
    u8 chapter, index, variant, code;
    s8 images[2];
    s8 field06, overlay, resource;
} MapResourceEntry;

typedef struct {
    s32 resource;
    float scale;
    u32 flags;
} MapKind;

extern MapResourceEntry g_map_resources[];
extern MapKind D_8018F810[];

#endif
