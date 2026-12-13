#include "game/rdp_setup_displaylist.h"

extern const double D_800AE3A0;
extern const double D_800AE3A8;
extern const double D_800AE3B0;

void func_0000FDC0(Fade *channel, u8 direction, s16 duration, s32 red, s32 green, s32 blue)
{
    channel->dir = direction;
    channel->cur = direction ? 255.0f : 0.0f;
    channel->start = channel->cur;
    channel->end = 255.0f - channel->cur;
    channel->step = (channel->end - channel->start) / duration;
    channel->r = red;
    channel->g = green;
    channel->b = blue;
}

static inline float unsigned_level(u32 raw, const double *bias)
{
    double level = (s32)raw;
    if ((s32)raw < 0) {
        level += *bias;
    }
    return (float)level;
}

void fade_channel_init_3ch(Fade *channel, s32 duration, s32 red, s32 green,
                           u32 blue, u32 start, u32 end)
{
    channel->cur = unsigned_level(start, &D_800AE3A0);
    channel->start = unsigned_level(start, &D_800AE3A8);
    channel->end = unsigned_level(end, &D_800AE3B0);
    if (end < start) {
        channel->dir = 1;
    } else {
        channel->dir = 0;
    }
    channel->r = red;
    channel->g = green;
    channel->b = blue;
    channel->step = (channel->end - channel->start) / (float)(s16)duration;
}
