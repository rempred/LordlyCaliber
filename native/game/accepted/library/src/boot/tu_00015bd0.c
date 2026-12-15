#include "common/audio_heap.h"
#include "common/mus_config.h"
#include "common/mus_synth.h"
#include "common/os_thread.h"
#include "game/mus_task_message.h"

typedef struct {
    u32 w0;
    u32 w1;
} Acmd;

typedef struct {
    s16 *ptr;
    u32 len;
} AudioBuffer;

static Thread D_800B18B0;
static u8 *D_800B1A60;
static AudioBuffer *D_800B1A64;
static Acmd *D_800B1A68;

AlGlobalsLike D_800E7D18;

extern MusTaskCallbacks *D_800A9B8C;
extern AudioBuffer *D_800A9B90;
extern u64 D_8009E050[];
extern u64 D_800ABDA0[];

L4Heap *func_00015f24(void);
u32 func_00015fd0(u32 retrace, u32 output_rate, u32 vsyncs_per_second, u32 extra_ratio);
void *func_00015edc(s32 size);
s32 func_0001c830(u32 frequency);
u32 ai_get_status(void);
u32 ai_get_len(void);
int ai_set_next_buffer(void *buffer, unsigned int bytes);
void func_00015734(void);
s32 func_00016074(u32 samples);
Acmd *func_00018c40(Acmd *commands, s32 *count, s16 *samples, s32 queued_samples);
u32 os_virtual_to_physical(void *address);

void func_00015d08(void *unused);

void func_00015bd0(MusConfig *config, s32 vsyncs_per_second, s32 fx_type)
{
    ALSynConfig audio_config;
    u32 i;
    s32 frame_size;
    audio_config.maxVVoices = audio_config.maxPVoices = config->channels;
    audio_config.maxUpdates = config->syn_updates;
    audio_config.dmaproc = func_000155c0(config->syn_num_dma_bufs, config->syn_dma_buf_size);
    audio_config.fxType = fx_type;
    audio_config.outputRate = func_0001c830(config->syn_output_rate);
    audio_config.heap = func_00015f24();
    func_00014d70(&D_800E7D18, &audio_config);
    frame_size = func_00015fd0(config->syn_retraceCount, audio_config.outputRate, vsyncs_per_second, 20);
    D_800B1A68 = func_00015edc(config->syn_rsp_cmds * sizeof(Acmd));
    D_800B1A64 = func_00015edc(3 * sizeof(AudioBuffer));
    for (i = 0; i < 3; i++) {
        D_800B1A64[i].ptr = func_00015edc(frame_size * 4);
    }
    D_800B1A60 = func_00015edc(0x2000);
    func_00024C60(&D_800B18B0, 3, func_00015d08, 0, D_800B1A60 + 0x2000, config->thread_priority);
    func_00024e20(&D_800B18B0);
}

void func_00015d08(void *unused)
{
    MusTask task;
    int command_count;
    u32 buffer_index = 0;
    task.data = (u64 *)D_800B1A68;
    task.ucode = D_8009E050;
    task.ucode_data = D_800ABDA0;
    D_800A9B8C->initialize();
    for (;;) {
        u32 status, queued_samples;
        Acmd *end;
        AudioBuffer *output;
        D_800A9B8C->wait();
        status = ai_get_status();
        queued_samples = ai_get_len() >> 2;
        if (status & 0x80000000) {
            continue;
        }
        func_00015734();
        /* The previous buffer is null until the first command list has been submitted. */
        if (D_800A9B90 && command_count) {
            ai_set_next_buffer(D_800A9B90->ptr, D_800A9B90->len * 4);
        }
        output = &D_800B1A64[buffer_index];
        output->len = func_00016074(queued_samples);
        end = func_00018c40(D_800B1A68, &command_count, (s16 *)os_virtual_to_physical(output->ptr), output->len);
        if (command_count) {
            task.size = (end - D_800B1A68) * sizeof(Acmd);
            D_800A9B8C->send(&task);
            D_800A9B90 = output;
        }
        buffer_index = (buffer_index + 1) % 3;
    }
}
