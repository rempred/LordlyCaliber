#include "game/sound_loader_calls.h"
extern SoundChannel D_800EB1F0, D_800EB240, D_800EB290;

s32 func_0003feb4(SoundChannel *channel, s32 command, u16 value, s32 priority)
{
    if (channel == &D_800EB1F0)
        func_0003ff4c(command, 4, value, priority, 0);
    else if (channel == &D_800EB240)
        func_0003ff4c(command, 5, value, priority, 0);
    else if (channel == &D_800EB290)
        func_0003ff4c(command, 6, value, priority, 2);
    else if (channel == 0)
        func_0003ff4c(command, 7, value, priority, 1);
    else
        return 0;
    return 1;
}
