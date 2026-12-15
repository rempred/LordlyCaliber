#include "common/mus_bank.h"
#include "common/mus_config.h"
#include "game/sound_channel.h"
#include "game/sound_loader_calls.h"

typedef struct {
    s32 saved;
    u8 unk_44[4];
    u8 *buffer;
} SoundBuffer;

#define CHANNEL_BUFFER(channel) ((SoundBuffer *)(channel).unk40)

extern u8 D_002B8BA0[], D_002BF250[], D_00423FF0[], D_00429CD0[];
extern u8 D_004E3140[], D_004F0FB0[];
extern u8 wave_bank_002BF250[], wave_bank_00429CD0[];
extern MusBank D_80164770, D_80104710;
extern MusFxBank D_8010A760;
extern MusConfig D_8010A710;
extern u8 D_800EBB00[], D_80118760[];
extern u8 *D_8016AF70, *D_80104700, *D_8016AF74;
extern s32 D_80164760;
extern SoundChannel g_bgm_sound_channel[];
extern SoundChannel D_800EB100, D_800EB150, D_800EB1A0;
extern SoundChannel D_800EB1F0, D_800EB240, D_800EB290;

void func_0001a380(u32 rom_address, u8 *destination, u32 bytes);
void func_000121b4(MusBank *bank, u8 *wave_bank);
void func_0001242c(void *state, int value);
void func_00011480(s16 command, s32 value);
void func_000111c0(MusConfig *config);
void func_00011440(void (*callback)(s16, s32));
s32 func_00011f08(s32 handle);
s32 func_00011e54(s32 handle, s32 frames);

void func_0003f1b0(void)
{
    func_0001a380((u32)D_002B8BA0, (u8 *)&D_80164770, (u32)D_002BF250 - (u32)D_002B8BA0);
    func_0001a380((u32)D_00423FF0, (u8 *)&D_80104710, (u32)D_00429CD0 - (u32)D_00423FF0);
    func_0001a380((u32)D_004E3140, (u8 *)&D_8010A760, (u32)D_004F0FB0 - (u32)D_004E3140);
    func_000121b4(&D_80164770, wave_bank_002BF250);
    func_000121b4(&D_80104710, wave_bank_00429CD0);
    func_0001237c(&D_8010A760);
    func_0001242c(&D_8010A760, (s32)&D_80104710);
}

void func_0003f27c(void)
{
    u8 *buffer;
    CHANNEL_BUFFER(g_bgm_sound_channel[0])->buffer = D_800EBB00;
    buffer = CHANNEL_BUFFER(g_bgm_sound_channel[0])->buffer + 0xA800;
    D_8016AF70 = buffer;
    D_80104700 = buffer;
    CHANNEL_BUFFER(D_800EB100)->buffer = buffer;
    CHANNEL_BUFFER(D_800EB150)->buffer = buffer;
    D_800EB240.unk28 = -1;
    D_800EB290.unk28 = -1;

    D_8016AF74 = D_800EBB00;
    D_80164760 = 0;
    D_8010A710.control_flag = 0;
    D_8010A710.channels = 32;
    D_8010A710.sched = 0;
    D_8010A710.thread_priority = 70;
    D_8010A710.heap = D_80118760;
    D_8010A710.heap_length = 0x4C000;
    D_8010A710.ptr = &D_80164770;
    D_8010A710.wbk = D_002BF250;
    D_8010A710.default_fxbank = 0;
    D_8010A710.fifo_length = 64;
    D_8010A710.syn_updates = 256;
    D_8010A710.syn_output_rate = 32000;
    D_8010A710.syn_rsp_cmds = 4096;
    D_8010A710.syn_retraceCount = 1;
    D_8010A710.syn_num_dma_bufs = 72;
    D_8010A710.syn_dma_buf_size = 960;
    func_000111c0(&D_8010A710);
    func_00011440(func_00011480);
}

void func_0003f3c4(void)
{
    func_0003f674(&g_bgm_sound_channel[0]);
    func_0003f674(&D_800EB100);
    func_0003f674(&D_800EB150);
    func_0003f674(&D_800EB1A0);
    func_0003f674(&D_800EB1F0);
    func_0003f674(&D_800EB240);
    func_0003f674(&D_800EB290);

    if (g_bgm_sound_channel[0].unk38 && g_bgm_sound_channel[0].param) {
        if (!--g_bgm_sound_channel[0].param) {
            if (func_00011f08(g_bgm_sound_channel[0].handle)) {
                func_00011e54(g_bgm_sound_channel[0].handle, 0);
                g_bgm_sound_channel[0].param = 1;
            } else if (g_bgm_sound_channel[0].unk38 == 2) {
                g_bgm_sound_channel[0].unk38 = 0;
                g_bgm_sound_channel[0].saved[0] = CHANNEL_BUFFER(g_bgm_sound_channel[0])->saved;
                func_0003fa18(&g_bgm_sound_channel[0]);
            }
        }
    }
    if (D_800EB100.unk38 && D_800EB100.param) {
        if (!--D_800EB100.param) {
            if (D_800EB100.unk38 == 2) {
                D_800EB100.unk38 = 0;
                D_800EB100.saved[0] = CHANNEL_BUFFER(D_800EB100)->saved;
                func_0003fa18(&D_800EB100);
            }
        }
    }
    if (D_800EB150.unk38 && D_800EB150.param) {
        if (!--D_800EB150.param) {
            if (D_800EB150.unk38 == 2) {
                D_800EB150.unk38 = 0;
                D_800EB150.saved[0] = CHANNEL_BUFFER(D_800EB150)->saved;
                func_0003fa18(&D_800EB150);
            }
        }
    } else if (D_800EB150.saved[0] && !func_00011f08(D_800EB150.handle)) {
        func_0003fa18(&D_800EB150);
    }
    if (D_800EB1A0.unk38 && D_800EB1A0.param) {
        if (!--D_800EB1A0.param) {
            if (D_800EB1A0.unk38 == 2) {
                D_800EB1A0.unk38 = 0;
                D_800EB1A0.saved[0] = CHANNEL_BUFFER(D_800EB1A0)->saved;
                func_0003fa18(&D_800EB1A0);
            }
        }
    }
    if (D_800EB1F0.unk38 && D_800EB1F0.param) {
        D_800EB1F0.param--;
    }
    if (D_800EB240.unk38 && D_800EB240.param) {
        D_800EB240.param--;
    }
    if (D_800EB290.unk38 && D_800EB290.param) {
        D_800EB290.param--;
    }
}

void func_0003f674(SoundChannel *channel)
{
    if (!channel->pending)
        return;
    func_0003F94C(channel);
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
