#ifndef OB64_GAME_LOADER_2447A0_H
#define OB64_GAME_LOADER_2447A0_H

#include "common/types.h"

typedef struct {
    s32 current, end;
    s16 radiusX, radiusY, centerX, centerY, field10, alpha;
    u8 direction;
} Loader244Counter;

void func_00248410(Loader244Counter *counter);
void func_00248754(Loader244Counter *counter);
u16 func_0024879C(Loader244Counter *counter);
void func_00248708(Loader244Counter *counter, u16 radiusX, u16 radiusY,
                   u16 centerX, u16 centerY, u16 field10, u16 alpha, u16 end, u8 direction);

#endif
