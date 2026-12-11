#include "common/mus_channel.h"

extern const double D_800AE4B0;

u8 *func_00014408(MusChannel *channel, u8 *cursor)
{
    u8 duration, level;
    duration = *cursor++;
    if (duration == 0) {
        duration = 1;
    }
    channel->unkBF = duration;
    channel->unk64 = 0x400 / duration;
    channel->unkC0 = *cursor++;
    duration = *cursor++;
    channel->unkC6 = duration;
    level = *cursor++;
    channel->unkC1 = level;
    channel->unk58 = (D_800AE4B0 / (float)duration) * (float)(level - channel->unkC0);
    duration = *cursor++;
    channel->unkC7 = duration;
    level = *cursor++;
    channel->unkC2 = level;
    channel->unk5C = (D_800AE4B0 / (float)duration) * (float)(level - channel->unkC1);
    duration = *cursor++;
    channel->unkC8 = duration;
    channel->unk60 = D_800AE4B0 / (float)duration;
    return cursor;
}
