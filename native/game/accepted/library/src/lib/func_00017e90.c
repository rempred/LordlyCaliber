#include "common/audio_filter.h"
#include "common/mus_effect.h"

typedef struct {
    u32 w0;
    u32 w1;
} Acmd;

float func_0001fa3c(L4Delay *delay, int count);
Acmd *func_000180a0(ALFx *effect, short *address, int buffer, int count, Acmd *commands);
u32 osVirtualToPhysical(void *address);
extern const double D_800AE5E0;

static inline void queue_resample(u16 pitch, s32 input_offset, s32 output_buffer, Acmd *packet, ALDelay *delay)
{
    packet->w0 = 0x05000000 | (osVirtualToPhysical(delay->rs->state) & 0xFFFFFF);
    packet->w1 = ((u32)delay->rs->first << 30) | (pitch << 14) |
                 ((input_offset | 0x2E0) << 2) | (output_buffer & 3);
}

Acmd *func_00017e90(ALFx *effect, ALDelay *delay, int output, Acmd *commands)
{
    s32 block_samples = 184;

    if (delay->rs) {
        short *address;
        s32 alignment_samples;
        u16 packed_pitch;
        int length = delay->output - delay->input;
        float modulation = func_0001fa3c((L4Delay *)delay, block_samples) / length;
        int pitch = (s32)(modulation * 32768.0f);
        float ratio = D_800AE5E0 - ((float)pitch / 32768.0f);
        float samples = delay->rs->delta + (float)block_samples * ratio;
        s32 sample_count = (s32)samples;

        delay->rs->delta = samples - sample_count;
        address = effect->input + (delay->rsdelta - delay->output);
        alignment_samples = ((s32)address & 7) >> 1;
        commands = func_000180a0(effect, address - alignment_samples, 0x2E0,
                                 sample_count + alignment_samples, commands);
        packed_pitch = (u16)(s32)(ratio * 32768.0f);
        queue_resample(packed_pitch, alignment_samples * 2, output >> 8, commands++, delay);
        delay->rs->first = 0;
        delay->rsdelta += sample_count - block_samples;
    } else {
        commands = func_000180a0(effect, effect->input - delay->output, output, block_samples, commands);
    }

    return commands;
}
