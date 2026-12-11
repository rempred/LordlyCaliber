#include "common/mus_channel.h"

extern const double D_800AE4C8, D_800AE4D0;

u8 *func_000146bc(MusChannel *channel, u8 *cursor)
{
    volatile u8 *speed = &channel->vib_speed;
    double rate;
    float amount;
    channel->vib_delay = *cursor++;
    *speed = *cursor++;
    rate = D_800AE4C8 / (float)*speed;
    amount = -(float)*cursor++;
    channel->vib_precalc = rate;
    channel->vib_amount = amount / D_800AE4D0;
    return cursor;
}
