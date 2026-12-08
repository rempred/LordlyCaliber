#include "common/mus_config.h"
#include "game/sound_channel.h"

typedef struct {
    u8 fields40[8];
    u8 *buffer;
} SoundBuffer;
#define CHANNEL_BUFFER(channel) (((SoundBuffer *)(channel).unk40)->buffer)

extern MusConfig D_8010A710;
extern SoundChannel g_bgm_sound_channel, D_800EB100, D_800EB150, D_800EB240, D_800EB290;
extern u8 D_800EBB00[], D_80118760[], D_002BF250[];
extern u8 *D_8016AF70, *D_80104700, *D_8016AF74;
extern s32 D_80164760;
extern MusBank D_80164770;
void func_00011480(s16 command, s32 value);
void func_000111c0(MusConfig *config);
void func_00011440(void (*callback)(s16, s32));

void func_0003f27c(void)
{
    u8 *buffer;
    CHANNEL_BUFFER(g_bgm_sound_channel) = D_800EBB00;
    buffer = CHANNEL_BUFFER(g_bgm_sound_channel) + 0xA800;
    D_8016AF70 = buffer;
    D_80104700 = buffer;
    CHANNEL_BUFFER(D_800EB100) = buffer;
    CHANNEL_BUFFER(D_800EB150) = buffer;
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
