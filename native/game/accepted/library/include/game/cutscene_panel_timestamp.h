#ifndef OB64_GAME_CUTSCENE_PANEL_TIMESTAMP_H
#define OB64_GAME_CUTSCENE_PANEL_TIMESTAMP_H

#include "common/types.h"

typedef struct {
    u8 unk00[2];
    u16 hi;
    u8 mid;
    u8 lo;
} TimeStamp;

extern TimeStamp *func_0028ab74(u8 index);

#endif
