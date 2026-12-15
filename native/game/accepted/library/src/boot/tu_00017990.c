#include "common/audio_filter.h"
#include "common/mus_effect.h"
#include "common/mus_synth.h"

typedef struct {
    u32 w0;
    u32 w1;
} Acmd;

extern AlGlobalsLike *D_800A9E54;
extern const double D_800AE5E0;

Acmd *func_00016100(s32 sampleOffset, Acmd *commands);
void func_0001c9f0(L4Lowpass *filter);
float func_0001fa3c(L4Delay *delay, int count);
u32 os_virtual_to_physical(void *address);

static Acmd *func_00017e90(ALFx *effect, ALDelay *delay, int output, Acmd *commands);
static Acmd *func_000180a0(ALFx *effect, s16 *cursor, s32 buffer, s32 count, Acmd *commands);
static Acmd *func_000181c8(ALFx *effect, s16 *cursor, s32 buffer, Acmd *commands);
static Acmd *func_000182e0(ALLowPass *lowpass, s32 buffer, Acmd *commands);

Acmd *func_00017990(s32 sampleOffset, Acmd *commands) {
    Acmd *packet;
    ALFx *effect = D_800A9E54->unk34->unk20;
    s16 i, input_buffer, output_buffer, input, output;
    s16 *in_ptr, *out_ptr, *prev_out_ptr = 0;
    ALDelay *delay;
    packet = func_00016100(sampleOffset, commands);
    input = 0x7C0;
    output = 0x930;
    input_buffer = 0;
    output_buffer = 0x170;
    {
        Acmd *command = packet++;
        command->w0 = 0x0C000000U | 0xDA83U;
        command->w1 = (0x7C0U << 16) | ((u32)input & 0xFFFF);
    }
    {
        Acmd *command = packet++;
        command->w0 = 0x0C000000U | 0x5A82U;
        command->w1 = (0x930U << 16) | ((u32)input & 0xFFFF);
    }
    packet = func_000181c8(effect, effect->input, input, packet);
    {
        Acmd *command = packet++;
        command->w0 = 0x02000000U | (output & 0xFFFFFFU);
        command->w1 = 184 * 2;
    }
    for (i = 0; i < effect->section_count; i++) {
        delay = &effect->delay[i];
        in_ptr = &effect->input[-delay->input];
        out_ptr = &effect->input[-delay->output];
        if (in_ptr == prev_out_ptr) {
            s16 saved = output_buffer;
            output_buffer = input_buffer;
            input_buffer = saved;
        } else {
            packet = func_000180a0(effect, in_ptr, input_buffer, 184, packet);
        }
        packet = func_00017e90(effect, delay, output_buffer, packet);
        if (delay->ffcoef) {
            {
                Acmd *command = packet++;
                command->w0 = 0x0C000000U | (u16)delay->ffcoef;
                command->w1 = ((u32)input_buffer << 16) | ((u32)output_buffer & 0xFFFF);
            }
            if (!delay->rs && !delay->lp) {
                packet = func_000181c8(effect, out_ptr, output_buffer, packet);
            }
        }
        if (delay->fbcoef) {
            {
                Acmd *command = packet++;
                command->w0 = 0x0C000000U | (u16)delay->fbcoef;
                command->w1 = ((u32)output_buffer << 16) | ((u32)input_buffer & 0xFFFF);
            }
            packet = func_000181c8(effect, in_ptr, input_buffer, packet);
        }
        if (delay->lp) {
            packet = func_000182e0(delay->lp, output_buffer, packet);
        }
        if (!delay->rs) {
            packet = func_000181c8(effect, out_ptr, output_buffer, packet);
        }
        if (delay->gain) {
            {
                Acmd *command = packet++;
                command->w0 = 0x0C000000U | (u16)delay->gain;
                command->w1 = ((u32)output_buffer << 16) | ((u32)output & 0xFFFF);
            }
        }
        prev_out_ptr = &effect->input[delay->output];
    }
    effect->input += 184;
    if (effect->input > &effect->base[effect->length]) {
        effect->input -= effect->length;
    }
    {
        Acmd *command = packet++;
        command->w0 = 0x0A000000U | (output & 0xFFFFFFU);
        command->w1 = (0x7C0U << 16) | (184 * 2);
    }
    return packet;
}

int func_00017ca0(L4Effect *effect, int selector, int *value)
{
    int parameter = (selector - 2) % 8;
    int setting;
    selector = (selector - 2) / 8;
    setting = *value;
    switch (parameter) {
    case 0: effect->delays[selector].input = setting & ~7; break;
    case 1: effect->delays[selector].output = setting & ~7; break;
    case 3: effect->delays[selector].field08 = setting; break;
    case 2: effect->delays[selector].field0a = setting; break;
    case 4: effect->delays[selector].field0c = setting; break;
    case 5:
        effect->delays[selector].rate = 2.0 * ((float)setting / 1000.0f) / D_800A9E54->outputRate;
        break;
    case 6:
        effect->delays[selector].depth = ((float)setting / 173123.404906676) *
            (effect->delays[selector].output - effect->delays[selector].input);
        break;
    case 7:
        if (effect->delays[selector].lowpass) {
            effect->delays[selector].lowpass->cutoff = setting;
            func_0001c9f0(effect->delays[selector].lowpass);
        }
        break;
    }
    return 0;
}

static inline void queue_resample(u16 pitch, s32 input_offset, s32 output_buffer, Acmd *packet, ALDelay *delay)
{
    packet->w0 = 0x05000000 | (os_virtual_to_physical(delay->rs->state) & 0xFFFFFF);
    packet->w1 = ((u32)delay->rs->first << 30) | (pitch << 14) |
                 ((input_offset | 0x2E0) << 2) | (output_buffer & 3);
}

static Acmd *func_00017e90(ALFx *effect, ALDelay *delay, int output, Acmd *commands)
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

static Acmd *func_000180a0(ALFx *effect, s16 *cursor, s32 buffer, s32 count, Acmd *commands) {
    Acmd *packet = commands;
    s32 after_end, before_end;
    s16 *updated_ptr, *delay_end;
    delay_end = &effect->base[effect->length];
    if (cursor < effect->base) {
        cursor += effect->length;
    }
    updated_ptr = cursor + count;
    if (updated_ptr > delay_end) {
        after_end = updated_ptr - delay_end;
        before_end = delay_end - cursor;
        {
            Acmd *command = packet++;
            command->w0 = 0x04000000U | (((before_end << 1) & 0xFFFU) << 12) | (buffer & 0xFFFU);
            command->w1 = os_virtual_to_physical(cursor);
        }
        {
            Acmd *command = packet++;
            command->w0 = 0x04000000U | (((after_end << 1) & 0xFFFU) << 12) | ((buffer + (before_end << 1)) & 0xFFFU);
            command->w1 = os_virtual_to_physical(effect->base);
        }
    } else {
        {
            Acmd *command = packet++;
            command->w0 = 0x04000000U | (((count << 1) & 0xFFFU) << 12) | (buffer & 0xFFFU);
            command->w1 = os_virtual_to_physical(cursor);
        }
    }
    return packet;
}

static Acmd *func_000181c8(ALFx *effect, s16 *cursor, s32 buffer, Acmd *commands) {
    Acmd *packet = commands;
    s32 after_end, before_end;
    s16 *updated_ptr, *delay_end;
    delay_end = &effect->base[effect->length];
    if (cursor < effect->base) {
        cursor += effect->length;
    }
    updated_ptr = cursor + 184;
    if (updated_ptr > delay_end) {
        after_end = updated_ptr - delay_end;
        before_end = delay_end - cursor;
        {
            Acmd *command = packet++;
            command->w0 = 0x06000000U | (((before_end << 1) & 0xFFFU) << 12) | (buffer & 0xFFFU);
            command->w1 = os_virtual_to_physical(cursor);
        }
        {
            Acmd *command = packet++;
            command->w0 = 0x06000000U | (((after_end << 1) & 0xFFFU) << 12) | ((buffer + (before_end << 1)) & 0xFFFU);
            command->w1 = os_virtual_to_physical(effect->base);
        }
    } else {
        {
            Acmd *command = packet++;
            command->w0 = 0x06000000U | (((184 << 1) & 0xFFFU) << 12) | (buffer & 0xFFFU);
            command->w1 = os_virtual_to_physical(cursor);
        }
    }
    return packet;
}

static Acmd *func_000182e0(ALLowPass *lowpass, s32 buffer, Acmd *commands) {
    Acmd *packet = commands;
    s32 buffer_index = buffer >> 8;
    {
        Acmd *command = packet++;
        command->w0 = 0x0B000000U | 32U;
        command->w1 = os_virtual_to_physical(lowpass->fcvec.fccoef);
    }
    {
        Acmd *command = packet++;
        command->w0 = 0x0E000000U | ((u32)(lowpass->first & 0xFFU) << 16) | (u16)lowpass->fgain;
        command->w1 = ((u32)(buffer_index & 0xFFU) << 24) | (os_virtual_to_physical(lowpass->fstate) & 0xFFFFFFU);
    }
    lowpass->first = 0;
    return packet;
}
