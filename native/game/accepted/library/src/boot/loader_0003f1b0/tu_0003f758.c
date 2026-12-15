#include "common/mus_bank.h"
#include "game/sound_channel_services.h"
#include "game/sound_loader_calls.h"
#include "game/sound_mix_calls.h"

typedef struct {
    u32 start, end;
} SoundRomRange;

typedef struct {
    s32 volume, pan;
} SoundMix;

/* Word fields inside the opaque ranges of SoundChannel. */
typedef struct {
    u8 reserved_10[8];
    s32 field_18;
    s32 field_1C;
    s32 field_20;
} ChannelFields10;

typedef struct {
    s32 field_40;
    s32 pan;
    u8 *song;
} ChannelFields40;

#define CHANNEL_10(channel) ((ChannelFields10 *)(channel)->unk10)
#define CHANNEL_40(channel) ((ChannelFields40 *)(channel)->unk40)

extern SoundChannel g_bgm_sound_channel, D_800EB100, D_800EB150, D_800EB1A0;
extern SoundChannel D_800EB1F0, D_800EB240, D_800EB290;
extern SoundRomRange D_800EB4F0[];
extern SoundMix D_800EB2E0[];
extern MusBank D_80104710;
extern s32 D_80164760;

s32 func_00011f08(s32 handle);
s32 func_00011e54(s32 handle, s32 frames);
void func_00011d08(u32 flags, s32 speed);
s32 func_0001212c(s32 handle, s32 pan);
s32 func_000120a0(s32 handle, s32 tempo);
s32 func_00012030(s32 handle, float value);
void func_0001a380(u32 rom_address, u8 *destination, u32 size);
s32 func_000118f0(void *song);
s32 func_00011b70(s32 index);

void func_0003f758(SoundChannel *channel)
{
    switch (channel->saved[1]) {
    case 1:
        if (!func_00011f08(channel->handle))
            CHANNEL_10(channel)->field_20 = 0;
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
        g_bgm_sound_channel.saved[0] = 0;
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
        g_bgm_sound_channel.saved[0] = 0;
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
        CHANNEL_40(channel)->pan = channel->saved[2];
        break;
    case 11:
        func_000120a0(channel->handle, channel->param);
        break;
    case 12:
        func_00012030(channel->handle, (u32)channel->param / 32768.0 - 1.0);
        break;
    }
}

void func_0003F94C(SoundChannel *channel)
{
    channel->saved[0] = channel->request;
    channel->saved[1] = channel->command;
    channel->saved[2] = channel->fade;
    channel->request = 0;
    channel->command = 0;
    channel->fade = 0;
}

void func_0003f974(SoundChannel *channel)
{
    if (!func_00011f08(channel->handle)) {
        g_bgm_sound_channel.unk38 = 0;
        func_0003fa18(channel);
        return;
    }
    if (channel->unk38 == 0) {
        if (channel->saved[2] != 0) {
            func_00011e54(channel->handle, channel->saved[2]);
            channel->param = channel->saved[2] + 3;
        } else {
            func_00011e54(channel->handle, 1);
            channel->param = 3;
        }
        channel->unk38 = 2;
        CHANNEL_40(channel)->field_40 = channel->saved[0];
    } else {
        CHANNEL_40(channel)->field_40 = channel->saved[0];
    }
}

static inline void start_channel(SoundChannel *channel, u32 index)
{
    if (&channel->handle == &D_800EB150.handle)
        func_000121f0(&D_80104710);
    channel->handle = func_000118f0(CHANNEL_40(channel)->song);
    /* KMC recomputes this byte offset after reloading the newly stored handle.
     * The mask drops only bits lost when scaling the index on the 32-bit target. */
    func_0001212c(*(volatile s32 *)&channel->handle,
                  D_800EB2E0[index & (~0U / sizeof(SoundMix))].pan);
}

void func_0003fa18(SoundChannel *channel)
{
    s32 index = channel->saved[0] - 1;

    if (func_00011f08(channel->handle))
        func_00011e54(channel->handle, 0);
    func_0001a380(D_800EB4F0[index].start, CHANNEL_40(channel)->song,
                  D_800EB4F0[index].end - D_800EB4F0[index].start + 4);
    func_000118c4(2, D_800EB2E0[index].volume);
    start_channel(channel, index);
    CHANNEL_10(channel)->field_20 = channel->saved[0];
}

void func_0003faf8(SoundChannel *channel)
{
    if (CHANNEL_10(channel)->field_18 != 0) {
        if (func_00011f08(channel->handle)) {
            func_00011e54(channel->handle, 0);
        }
    } else if (channel->unk28 != -1 && func_00011f08(channel->unk28)) {
        func_00011e54(channel->unk28, 0);
    }
    channel->unk28 = channel->handle;
    func_000121f0(&D_80104710);
    channel->handle = func_00011b70(channel->saved[0] - 1);
    CHANNEL_10(channel)->field_20 = channel->saved[0];
}

void func_0003fb94(SoundChannel *channel, s32 id)
{
    if (channel == &D_800EB1F0 || channel == &D_800EB240 || channel == 0) {
        func_0003feb4(channel, 1, id, 0x4000);
    } else if (channel == &D_800EB290) {
        func_0003feb4(channel, 2, 0, 0x4000);
        func_0003feb4(channel, 1, id, 0x4000);
    } else {
        channel->request = id + 1;
        channel->fade = 4;
        channel->pending = 1;
    }
}

void func_0003FC40(SoundChannel *channel, s32 id, s32 fade)
{
    channel->request = id + 1;
    channel->fade = fade;
    channel->pending = 1;
}

/* The seven resident channels are contiguous, starting at 0x800EB0B0. */
#define BGM_CHANNEL(i) (*(SoundChannel *)((u32)&g_bgm_sound_channel + (i) * sizeof(SoundChannel)))

void func_0003fc58(SoundChannel *channel)
{
    if (!func_0003feb4(channel, 2, 0, 0x4000)) {
        channel->command = 5;
        channel->param = 4;
        channel->pending = 1;
    }
}

void func_0003fca4(void)
{
    g_bgm_sound_channel.saved[0] = 0;
    BGM_CHANNEL(1).saved[0] = 0;
    BGM_CHANNEL(2).saved[0] = 0;
    BGM_CHANNEL(3).saved[0] = 0;
    BGM_CHANNEL(4).saved[0] = 0;
    BGM_CHANNEL(5).saved[0] = 0;
    BGM_CHANNEL(6).saved[0] = 0;
    func_00011d08(3U, 0);
}

void func_0003fcfc(void)
{
    g_bgm_sound_channel.saved[0] = 0;
    BGM_CHANNEL(1).saved[0] = 0;
    BGM_CHANNEL(2).saved[0] = 0;
    BGM_CHANNEL(3).saved[0] = 0;
    func_00011d08(2U, 0);
}

void func_0003fd3c(void)
{
    BGM_CHANNEL(4).saved[0] = 0;
    BGM_CHANNEL(5).saved[0] = 0;
    BGM_CHANNEL(6).saved[0] = 0;
    func_00011d08(1U, 0);
}

void func_0003fd74(SoundChannel *channel, s32 frames)
{
    if (!func_0003feb4(channel, 2, frames, 0x4000)) {
        channel->command = 5;
        channel->param = frames;
        channel->pending = 1;
    }
}

void func_0003FDC8(SoundChannel *channel, s32 param)
{
    channel->command = 2;
    channel->param = param;
    channel->pending = 1;
}

void func_0003fde0(SoundChannel *channel)
{
    func_00011f08(channel->handle);
}

void func_0003FDFC(SoundChannel *channel, s32 param)
{
    channel->command = 11;
    channel->param = param;
    channel->pending = 1;
}

void func_0003FE14(SoundChannel *channel, s32 param)
{
    channel->command = 3;
    channel->param = param;
    channel->pending = 1;
}

void func_0003FE2C(SoundChannel *channel, s32 param)
{
    channel->command = 9;
    channel->param = param;
    channel->pending = 1;
}

void func_0003FE44(SoundChannel *channel, s32 param)
{
    channel->command = 12;
    channel->param = param;
    channel->pending = 1;
}

void func_0003FE5C(s32 value)
{
    D_80164760 = value;
}
