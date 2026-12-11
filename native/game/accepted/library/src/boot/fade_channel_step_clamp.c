#include "game/rdp_setup_displaylist.h"

s32 fade_channel_step_clamp(Fade *channel)
{
    s32 finished = 0;
    channel->cur += channel->step;
    if (channel->dir) {
        if (channel->cur <= channel->end) {
            channel->cur = channel->end;
            finished = 255;
        }
    } else {
        if (channel->end <= channel->cur) {
            channel->cur = channel->end;
            finished = 255;
        }
    }
    return finished;
}
