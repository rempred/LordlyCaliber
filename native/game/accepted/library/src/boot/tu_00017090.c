#include "common/mus_voice.h"

#define MOVE_BUFFER(packet, in, out, length)                                                       \
    {                                                                                              \
        Acmd *command = (packet);                                                                  \
        command->w0 = 0x0A000000U | ((in) & 0xFFFFFFU);                                            \
        command->w1 = ((u32)(u16)(out) << 16) | ((length) & 0xFFFFU);                              \
    }

#define CLEAR_BUFFER(packet, address, length)                                                      \
    {                                                                                              \
        Acmd *command = (packet);                                                                  \
        command->w0 = 0x02000000U | ((address) & 0xFFFFFFU);                                       \
        command->w1 = (length);                                                                    \
    }

typedef struct {
    u32 w0, w1;
} Acmd;

void mem_byte_copy(const void *src, void *dest, s32 len);

static Acmd *func_00017664(Acmd *commands, N_PVoice *voice, s32 samples, s32 nbytes, s16 output,
                           s16 input, u32 flags);

Acmd *func_00017090(N_PVoice *source, s16 *output, s32 count, Acmd *commands)
{
    N_PVoice *voice;
    s16 input_buffer;
    s32 decoded_partial, looping, chunk_samples, buffered_samples, decode_samples, frames,
        compressed_bytes, overflow, missing_samples;
    s32 temporary_offset, destination;
    Acmd *packet;
    decoded_partial = 0;
    packet = commands;
    voice = source;
    if (!count)
        return commands;
    commands++;
    packet->w0 = 0x0B000000U | (voice->dc_bookSize & 0xFFFFFF);
    packet->w1 = (u32)voice->dc_table->waveInfo.adpcmWave.book->book & 0x1FFFFFFF;
    input_buffer = 0;
    looping = 0;
    if (count + voice->dc_sample > voice->dc_loop.end)
        looping = voice->dc_loop.count > 0;
    chunk_samples = count;
    if (looping)
        chunk_samples = voice->dc_loop.end - voice->dc_sample;
    if (voice->dc_lastsam)
        buffered_samples = 16 - voice->dc_lastsam;
    else
        buffered_samples = 0;
    decode_samples = chunk_samples - buffered_samples;
    if (decode_samples < 0)
        decode_samples = 0;
    frames = (decode_samples + 15) >> 4;
    compressed_bytes = frames * 9;
    if (looping) {
        commands = func_00017664(commands, voice, decode_samples, compressed_bytes, *output,
                                 input_buffer, voice->dc_first);
        if (voice->dc_lastsam)
            *output += voice->dc_lastsam * 2;
        else
            *output += 32;
        voice->dc_lastsam = voice->dc_loop.start & 15;
        voice->dc_memin = (int)(voice->dc_table->base + ((voice->dc_loop.start >> 4) + 1) * 9);
        voice->dc_sample = voice->dc_loop.start;
        destination = *output;
        while (chunk_samples < count) {
            temporary_offset = (destination + ((frames + 1) << 5) + 16) & ~31;
            count -= chunk_samples;
            destination += chunk_samples << 1;
            if (voice->dc_loop.count != (u32)-1 && voice->dc_loop.count != 0)
                voice->dc_loop.count--;
            chunk_samples = (u32)count < voice->dc_loop.end - voice->dc_loop.start
                                ? count
                                : voice->dc_loop.end - voice->dc_loop.start;
            decode_samples = chunk_samples - 16 + voice->dc_lastsam;
            if (decode_samples < 0)
                decode_samples = 0;
            frames = (decode_samples + 15) >> 4;
            compressed_bytes = frames * 9;
            commands = func_00017664(commands, voice, decode_samples, compressed_bytes,
                                     temporary_offset, input_buffer, voice->dc_first | 2);
            MOVE_BUFFER(commands++, temporary_offset + (voice->dc_lastsam << 1), destination,
                        chunk_samples << 1);
        }
        voice->dc_lastsam = (count + voice->dc_lastsam) & 15;
        voice->dc_sample += count;
        voice->dc_memin += frames * 9;
        return commands;
    } else {
        overflow = (u8 *)voice->dc_memin + compressed_bytes -
                   (voice->dc_table->base + voice->dc_table->len);
        if (overflow < 0)
            overflow = 0;
        chunk_samples = frames << 4;
        missing_samples = (overflow / 9) << 4;
        if (missing_samples > chunk_samples + buffered_samples)
            missing_samples = chunk_samples + buffered_samples;
        compressed_bytes -= overflow;
        if (missing_samples - (missing_samples & 15) < count) {
            decoded_partial = 1;
            commands = func_00017664(commands, voice, chunk_samples - missing_samples,
                                     compressed_bytes, *output, input_buffer, voice->dc_first);
            if (voice->dc_lastsam)
                *output += voice->dc_lastsam * 2;
            else
                *output += 32;
            voice->dc_lastsam = (count + voice->dc_lastsam) & 15;
            voice->dc_sample += count;
            voice->dc_memin += frames * 9;
        } else {
            voice->dc_lastsam = 0;
            voice->dc_memin += frames * 9;
        }
        if (missing_samples) {
            voice->dc_lastsam = 0;
            if (decoded_partial)
                decode_samples = (buffered_samples + chunk_samples - missing_samples) << 1;
            else
                decode_samples = 0;
            CLEAR_BUFFER(commands++, decode_samples + *output, missing_samples << 1);
        }
    }

    return commands;
}

void func_000174d8(void *filter, s32 paramID, void *param)
{
    N_PVoice *voice = filter;
    switch (paramID) {
    case 5:
        voice->dc_table = param;
        voice->dc_memin = (s32)voice->dc_table->base;
        voice->dc_sample = 0;
        switch (voice->dc_table->type) {
        case 0:
            voice->dc_table->len = 9 * ((s32)(voice->dc_table->len / 9));
            voice->dc_bookSize = 2 * voice->dc_table->waveInfo.adpcmWave.book->order *
                             voice->dc_table->waveInfo.adpcmWave.book->npredictors * 8;
            if (voice->dc_table->waveInfo.adpcmWave.loop) {
                voice->dc_loop.start = voice->dc_table->waveInfo.adpcmWave.loop->start;
                voice->dc_loop.end = voice->dc_table->waveInfo.adpcmWave.loop->end;
                voice->dc_loop.count = voice->dc_table->waveInfo.adpcmWave.loop->count;
                mem_byte_copy(voice->dc_table->waveInfo.adpcmWave.loop->state, voice->dc_lstate, 0x20);
            } else {
                voice->dc_loop.start = voice->dc_loop.end = voice->dc_loop.count = 0;
            }
            break;
        case 1:
            if (voice->dc_table->waveInfo.rawWave.loop) {
                voice->dc_loop.start = voice->dc_table->waveInfo.rawWave.loop->start;
                voice->dc_loop.end = voice->dc_table->waveInfo.rawWave.loop->end;
                voice->dc_loop.count = voice->dc_table->waveInfo.rawWave.loop->count;
            } else {
                voice->dc_loop.start = voice->dc_loop.end = voice->dc_loop.count = 0;
            }
            break;
        default:
            break;
        }
        break;
    case 4:
        voice->dc_lastsam = 0;
        voice->dc_first = 1;
        voice->dc_sample = 0;
        if (voice->dc_table) {
            voice->dc_memin = (s32)voice->dc_table->base;
            if (voice->dc_table->type == 0) {
                if (voice->dc_table->waveInfo.adpcmWave.loop) {
                    voice->dc_loop.count = voice->dc_table->waveInfo.adpcmWave.loop->count;
                }
            } else if (voice->dc_table->type == 1) {
                if (voice->dc_table->waveInfo.rawWave.loop) {
                    voice->dc_loop.count = voice->dc_table->waveInfo.rawWave.loop->count;
                }
            }
        }
        break;
    default:
        break;
    }
}

static Acmd *func_00017664(Acmd *commands, N_PVoice *voice, s32 samples, s32 nbytes, s16 output,
                           s16 input, u32 flags)
{
    s32 alignment, address;
    if (nbytes > 0) {
        address = (voice->dc_dma)(voice->dc_memin, nbytes, voice->dc_dmaState);
        alignment = address & 0x7;
        nbytes += alignment;
        {
            Acmd *command = commands++;
            u32 length = nbytes + 8 - (nbytes & 7);

            command->w0 = 0x04000000U | ((length & 0xFFF) << 12) | (input & 0xFFF);
            command->w1 = address - alignment;
        }
    } else {
        alignment = 0;
    }
    if (flags & 2) {
        Acmd *command = commands++;
        command->w0 = 0x0F000000U;
        command->w1 = (u32)voice->dc_lstate & 0x1FFFFFFF;
    }
    {
        Acmd *command = commands++;
        command->w0 = 0x01000000U | ((u32)voice->dc_state & 0xFFFFFF);
        command->w1 = ((flags & 15) << 28) | (((u32)samples * 2 & 0xFFF) << 16) |
                      ((alignment & 15) << 12) | (output & 0xFFF);
    }
    voice->dc_first = 0;
    return commands;
}
