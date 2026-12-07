#ifndef OB64_GAME_LOADER_2447A0_FRAME_H
#define OB64_GAME_LOADER_2447A0_FRAME_H
#include "game/loader_2447a0_vertex.h"

typedef struct {
    void *field00, *field04;
    u8 (*matrices)[64];
    void *field0C;
    Loader244Vertex *vertices;
} Loader244Frame;

void func_00247B40(Loader244Frame *frame);
void func_0024804C(Loader244Frame *frame);
void D_801D40EC(Loader244Frame *frame);
#endif
