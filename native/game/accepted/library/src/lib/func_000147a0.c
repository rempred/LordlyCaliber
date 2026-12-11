#include "common/mus_channel.h"

extern const double D_800AE4D8;

u8 *func_000147a0(MusChannel *channel, u8 *cursor)
{
    s32 value = *cursor++;
    float offset;
    if (value & 0x80) {
        value |= ~0xFF;
    }
    offset = (float)value / D_800AE4D8;
    channel->unk30 = channel->unk30 - channel->unk90 + offset;
    channel->unk90 = offset;
    return cursor;
}
