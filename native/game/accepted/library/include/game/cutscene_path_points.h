#ifndef OB64_GAME_CUTSCENE_PATH_POINTS_H
#define OB64_GAME_CUTSCENE_PATH_POINTS_H

#include "common/types.h"

typedef struct {
    u16 x;
    u16 y;
} CutscenePathPoint;

typedef struct {
    CutscenePathPoint points[16];
    u8 first_directions[16];
    u8 second_directions[16];
    u8 columns[16];
    u8 rows[16];
} CutscenePathPoints;

typedef struct {
    u8 offsets[3];
} CutscenePointOffsets;

extern const CutscenePointOffsets D_8023E178;

#endif
