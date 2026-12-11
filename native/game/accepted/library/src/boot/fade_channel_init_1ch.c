#include "game/rdp_setup_displaylist.h"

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
