#include "game/sound_mix_calls.h"
#include "game/sound_loader_calls.h"
s32 func_00011f08(s32 handle);
s32 func_00011e54(s32 handle, s32 frames);
void func_00011d08(u32 flags, s32 speed);
s32 func_0001212c(s32 handle, s32 pan);
s32 func_000120a0(s32 handle, s32 tempo);
s32 func_00012030(s32 handle, float value);
extern SoundChannel D_800EB0B0, D_800EB100, D_800EB150, D_800EB1A0;
extern SoundChannel D_800EB1F0, D_800EB240, D_800EB290;

void func_0003f758(SoundChannel *channel)
{
    switch (channel->saved[1]) {
    case 1:
        if (!func_00011f08(channel->handle))
            *(s32 *)&channel->unk10[0x10] = 0;
        break;
    case 2:
        func_000118c4(2, channel->param);
        break;
    case 3:
        func_00011f60(channel->handle, channel->param);
        break;
    case 4:
        channel->saved[0] = 0;
        channel->saved[2] = 0;
        func_00011e54(channel->handle, 0);
        break;
    case 5:
        channel->saved[0] = 0;
        func_00011e54(channel->handle, channel->param);
        break;
    case 6:
        D_800EB0B0.saved[0] = 0;
        D_800EB100.saved[0] = 0;
        D_800EB150.saved[0] = 0;
        D_800EB1A0.saved[0] = 0;
        func_00011d08(2, channel->saved[2]);
        break;
    case 7:
        D_800EB1F0.saved[0] = 0;
        D_800EB240.saved[0] = 0;
        D_800EB290.saved[0] = 0;
        func_00011d08(1, channel->saved[2]);
        break;
    case 8:
        D_800EB0B0.saved[0] = 0;
        D_800EB100.saved[0] = 0;
        D_800EB150.saved[0] = 0;
        D_800EB1A0.saved[0] = 0;
        D_800EB1F0.saved[0] = 0;
        D_800EB240.saved[0] = 0;
        D_800EB290.saved[0] = 0;
        func_00011d08(3, channel->saved[2]);
        break;
    case 9:
        func_00011fc0(channel->handle, channel->param);
        break;
    case 10:
        func_0001212c(channel->handle, channel->saved[2]);
        *(s32 *)&channel->unk40[4] = channel->saved[2];
        break;
    case 11:
        func_000120a0(channel->handle, channel->param);
        break;
    case 12:
        func_00012030(channel->handle, (u32)channel->param / 32768.0 - 1.0);
        break;
    }
}

static void func_0003F94C(SoundChannel *channel)
{
    channel->saved[0] = channel->request;
    channel->saved[1] = channel->command;
    channel->saved[2] = channel->fade;
    channel->request = 0;
    channel->command = 0;
    channel->fade = 0;
}
