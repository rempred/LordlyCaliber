#ifndef OB64_GAME_LOADER_2447A0_POSE_H
#define OB64_GAME_LOADER_2447A0_POSE_H
#include "common/types.h"

typedef struct {
    s32 handle, field04;
    s16 sequence, step, delay, frame, x, y, z;
    u8 levels[16], increments[16];
    u8 savedSequence[4], savedStep[4], loopSequence[4], loopStep[4], remaining[4];
    u8 depth, loops;
} Loader244Pose;

void func_00244E70(Loader244Pose *state);
#endif
