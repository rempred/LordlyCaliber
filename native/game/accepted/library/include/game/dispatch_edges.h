#ifndef OB64_DISPATCH_EDGES_H
#define OB64_DISPATCH_EDGES_H

#include "common/types.h"
#include "game/resource_dispatcher.h"

typedef struct {
    u8 fields00[0x34];
    s32 x, y;
} DispatchEdgePosition;

typedef struct {
    u8 fields00[0xA8];
    DispatchEdgePosition *entries[4];
    u8 fieldsB8[0x834 - 0xB8];
    s16 width, height;
    u8 fields838[6];
    u8 mask, active;
} DispatchEdges;

typedef struct {
    u8 fields00[0x1AC0];
    DispatchEdgePosition *records[30];
} DispatchEdgeScene;

extern DispatchEdges *D_8022A970;
extern DispatchEdgeScene *g_cutscene_scene_manager;

#endif
