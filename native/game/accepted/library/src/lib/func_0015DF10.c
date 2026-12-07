#include "common/types.h"
#include "game/sound_channel_services.h"

extern u16 g_func_0015DF10_table[];
extern u8 g_func_0015DF10_match[];
extern u8 g_func_0015DF10_default[];

void func_0015DF10(u32 value)
{
    u32 index;
    SoundChannel *channel;

    for (index = 0; index < 15; index++) {
        if (value == g_func_0015DF10_table[index]) {
            channel = (SoundChannel *)g_func_0015DF10_match;
            goto dispatch;
        }
    }
    channel = (SoundChannel *)g_func_0015DF10_default;
dispatch:
    func_0003fb94(channel, value);
}
