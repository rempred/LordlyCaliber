#ifndef OB64_GAME_RESOURCE_DISPATCHER_TYPES_H
#define OB64_GAME_RESOURCE_DISPATCHER_TYPES_H

#include "common/types.h"

typedef struct { int words[16]; } DispatchMatrix;

typedef struct {
    float scale_step_x, scale_step_y;
    float field08;
    float offset_step_x, offset_step_y;
    float pad14[4];
    float scale_x, scale_y, field2C;
    float offset_x, offset_y;
    unsigned char pad38[0x10];
    short duration;
} DispatchTransform;

typedef struct {
    short duration;
    short elapsed;
} DispatchCounter;

typedef struct {
    short top, bottom, start_top, start_bottom;
    short elapsed, duration, hold;
} DispatchScissor;

typedef struct {
    u8 pad00[0x20];
    DispatchMatrix transforms[3];
    void (*draw)(void *, int, int);
    u8 padE4[0x58];
    u8 alpha;
    u8 pad13D[4];
    u8 flags;
} DispatchActor;

#endif
