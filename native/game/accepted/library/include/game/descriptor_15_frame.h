#ifndef OB64_DESCRIPTOR_15_FRAME_H
#define OB64_DESCRIPTOR_15_FRAME_H

#include "game/dispatch_view.h"
#include "game/loader_2447a0_vertex.h"

typedef struct {
    u8 pad00[8];
    DispatchMatrix *matrices;
    u8 pad0C[4];
    Loader244Vertex *vertices;
} Descriptor15Frame;

extern u16 gCardMatrixCount, D_800E79E0;
#endif
