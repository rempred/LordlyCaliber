#ifndef OB64_GAME_OVL09_HELP_MARKERS_H
#define OB64_GAME_OVL09_HELP_MARKERS_H

#include "common/types.h"

typedef struct {
    s16 x, y;
    u8 right, left, down, up;
    u16 flags;
} Marker;

typedef struct {
    Marker *markers;
    u8 current, field05;
    u8 pad06[2];
    u32 key;
} MarkerList;

extern MarkerList D_80213EA0[6];

#endif
