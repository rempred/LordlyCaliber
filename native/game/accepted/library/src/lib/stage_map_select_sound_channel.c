/*
 * Choose one of two sound channels for stage map and scenario effects.
 * Match the sound ID against the first 15 entries of g_func_0015DF10_table
 * before dispatching it to func_0003fb94.
 */
#include "common/types.h"
#include "game/sound_channel_services.h"

extern u16 g_func_0015DF10_table[];
extern SoundChannel D_800EB240;
extern SoundChannel D_800EB290;

void func_0015DF10(u32 value)
{
    u32 index;
    SoundChannel *channel;

    for (index = 0; index < 15; index++) {
        if (value == g_func_0015DF10_table[index]) {
            channel = &D_800EB240;
            goto dispatch;
        }
    }
    channel = &D_800EB290;
dispatch:
    func_0003fb94(channel, value);
}
