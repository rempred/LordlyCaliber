#include "common/mus_channel.h"
#include "common/mus_voice.h"

typedef struct {
    u16 wave;
    u16 envelope;
    u8 pan;
    u8 note;
} MusDrum;

typedef struct {
    u8 pad00[4];
    s32 count;
    s32 unk08;
    u32 *channels;
    u32 *volumes;
    u32 *pitchbends;
    u8 *envelopes;
    MusDrum *drums;
    u16 *wavetable;
    u32 master;
    s32 relocated;
} MusSong;

extern u8 *(*D_800A98B0[])(MusChannel *, u8 *);
extern const double D_800AE418;
extern s32 D_800B1818;
void func_000131c4(MusChannel *channel);
void func_00013410(void *channel);
void func_00012ee8(MusChannel *channel, s32 voice);
void func_00018640(N_ALVoice *voice, u8 value);

typedef struct {
    u8 pad00[0x28];
    float *pitch;
    void **waves;
} MusBankView;

typedef struct {
    u8 attack_ticks, attack_level;
    u8 decay_ticks, decay_level;
    u8 release_ticks, release_level;
    u8 hold_ticks;
} MusEnvelope;

typedef struct {
    u8 pad00[0x14];
    u16 *wavetable;
} MusWaveMap;

void func_0001299c(MusChannel *channel, s32 voice)
{
    u8 *cursor = (u8 *)channel->unk04;
    u8 length_byte, stream_byte, velocity;
    s32 note;
    u16 wave;
    MusSong *song;
    MusBankView *bank;

    if (cursor) {
read_command:
        stream_byte = *cursor;
        if (stream_byte >= 0x80) {
            cursor = D_800A98B0[stream_byte & 0x7F](channel, cursor + 1);
            if (cursor) goto read_command;
        }
    }
    channel->unk04 = (s32)cursor;
    if (!cursor) goto end_stream;

    channel->unk4C = channel->unk50;
    note = *(u8 *)(channel->unk04++);
    if (channel->velon) {
        velocity = *(u8 *)(channel->unk04++);
        if (velocity >= 0x80) {
            velocity &= 0x7F;
            channel->velon = 0;
            channel->unkD3 = velocity;
        }
        if (note != 96) channel->unkBB = velocity;
    } else {
        channel->unkBB = channel->unkD3;
    }
    if (channel->length) {
        if (channel->unkB7) {
            channel->unkB7 = 0;
            length_byte = *(u8 *)(channel->unk04++);
            if (length_byte < 0x80) channel->unk9A = length_byte;
            else channel->unk9A = ((length_byte & 0x7F) << 8) + *(u8 *)(channel->unk04++);
        } else {
            channel->unk9A = channel->length;
        }
    } else {
        length_byte = *(u8 *)(channel->unk04++);
        if (length_byte < 0x80) channel->unk9A = length_byte;
        else channel->unk9A = ((length_byte & 0x7F) << 8) + *(u8 *)(channel->unk04++);
    }

    channel->unk40 = channel->unk3C;
    channel->unk3C += channel->unk9A << 8;
    channel->unkD0 = channel->unkCF;
    channel->unkAA = 0;
    channel->unkD1 = 0;
    song = channel->unk74;
    if (song && !channel->unk84 && song->wavetable[channel->unkAE] == 0xFFFF) {
        note = 96;
    }
    if (note == 96) goto rest_note;

    bank = (MusBankView *)channel->unk7C;
    if (channel->unk84) {
        MusDrum *drums = (MusDrum *)channel->unk84;
        channel->unkAE = drums[note].wave;
        channel->unkBD = ((MusDrum *)channel->unk84)[note].pan >> 1;
        {
            s32 envelope_index;
            u32 address;
            u8 *envelopes;
            s32 level, ticks;
            double scale;

            envelopes = ((MusSong *)channel->unk74)->envelopes;
            envelope_index = ((MusDrum *)channel->unk84)[note].envelope;
            address = envelope_index * sizeof(MusEnvelope) + (u32)envelopes;
            ticks = *(u8 *)address;
            cursor = (u8 *)address;
            if (ticks == 0) ticks = 1;
            channel->unkBF = ticks;
            channel->unk64 = 0x400 / ticks;
            channel->unkC0 = ((MusEnvelope *)cursor)->attack_level;

            stream_byte = ((MusEnvelope *)cursor)->decay_ticks;
            channel->unkC6 = stream_byte;
            scale = D_800AE418;
            level = ((MusEnvelope *)cursor)->decay_level;
            channel->unkC1 = level;
            channel->unk58 = (scale / (float)stream_byte) * (float)(level - channel->unkC0);

            stream_byte = ((MusEnvelope *)cursor)->release_ticks;
            channel->unkC7 = stream_byte;
            level = ((MusEnvelope *)cursor)->release_level;
            channel->unkC2 = level;
            channel->unk5C = (scale / (float)stream_byte) * (float)(level - channel->unkC1);

            stream_byte = ((MusEnvelope *)cursor)->hold_ticks;
            channel->unkC8 = stream_byte;
            channel->unk60 = scale / (float)stream_byte;
        }
        note = ((MusDrum *)channel->unk84)[note].note;
    }
    if (!channel->env) func_000131c4(channel);
    if (channel->unkD4) func_00013410(channel);

    wave = channel->unkAE;
    if (channel->unk74) {
        wave = ((MusSong *)channel->unk74)->wavetable[wave];
    } else {
        wave = ((MusWaveMap *)channel->unk78)->wavetable[wave];
    }
    if (!channel->trigger) {
        channel->pdata = bank->waves[wave];
        if (channel->unkC9 && channel->unkA0) {
            channel->unkA0 = 0;
            func_00018810(&D_800B1808[voice], 0, D_800B1818);
        } else {
            func_00012ee8(channel, voice);
        }
    }
    channel->unk2C = (float)note + bank->pitch[wave];
    stream_byte = channel->unkB9 * (1 - channel->unkBA);
    channel->unk2C += (stream_byte & 0x80) ? stream_byte - 256 : stream_byte;
    {
        u8 mix = channel->unkCA;
        if (mix != channel->unkCC) {
            channel->unkCC = mix;
            func_00018640(&D_800B1808[voice], channel->unkCB + (((128 - channel->unkCB) * mix) >> 7));
        }
    }
    return;

rest_note:
    if (channel->unkC3 < 4) {
        channel->unkC3 = 4;
        channel->unkC5 = 1;
        channel->unk54 = channel->unk0C;
        channel->unkCD = channel->unkC4;
    }
    return;

end_stream:
    if (channel->unkC9) {
        channel->unkC9 = 0;
        func_00018810(&D_800B1808[voice], 0, D_800B1818);
        func_00018950(&D_800B1808[voice]);
    }
}
