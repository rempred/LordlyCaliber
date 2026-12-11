#include "common/mus_channel.h"

extern const double D_800AE4B8, D_800AE4C0;

u8 *func_0001464c(MusChannel *channel, u8 *cursor)
{
    channel->vib_delay = *cursor++;
    channel->vib_speed = *cursor++;
    channel->vib_amount = (float)*cursor++ / D_800AE4B8;
    channel->vib_precalc = D_800AE4C0 / (float)channel->vib_speed;
    return cursor;
}
