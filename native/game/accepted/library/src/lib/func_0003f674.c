#include "game/sound_loader_calls.h"
void func_0003f674(SoundChannel *channel)
{
    if (!channel->pending)
        return;
    func_800EA3BC(channel);
    switch (channel->unk00) {
    case 1:
    case 2:
    case 3:
    case 4:
        if (channel->saved[1])
            func_0003f758(channel);
        if (channel->saved[0])
            func_0003f974(channel);
        break;
    case 5:
        *(s32 *)&channel->unk10[8] = 0;
        if (channel->saved[1])
            func_0003f758(channel);
        if (channel->saved[0])
            func_0003faf8(channel);
        break;
    case 6:
        *(s32 *)&channel->unk10[8] = 0;
        if (channel->saved[1])
            func_0003f758(channel);
        if (channel->saved[0])
            func_0003faf8(channel);
        break;
    case 7:
        *(s32 *)&channel->unk10[8] = 1;
        if (channel->saved[1])
            func_0003f758(channel);
        if (channel->saved[0])
            func_0003faf8(channel);
        break;
    }
    channel->pending = 0;
}
