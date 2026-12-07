#include "common/types.h"
#include "game/sound_channel_services.h"

extern SoundChannel D_800EB240;
extern SoundChannel D_800EB290;

void func_0007d064(s32 request)
{
    if (request == 0) {
        func_0003fb94(&D_800EB290, 0);
    } else {
        func_0003fb94(&D_800EB240, request);
    }
}
