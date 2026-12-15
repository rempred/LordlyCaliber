#include "common/mus_bank.h"
#include "common/mus_channel.h"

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


extern const double D_800AE4E0;
extern s32 D_800B1804;
extern MusChannel *D_800B180C;
extern s32 D_800B1814;
extern const double D_800AE4B8;
extern const double D_800AE4C0;
extern const double D_800AE4C8;
extern const double D_800AE4D0;
extern const double D_800AE4D8;
extern s32 D_800B1830;
extern s32 D_800B1840;

s32 func_00013aa4(s32 range);
s32 func_00013f24(MusFxBank *bank, s32 number, s32 volume, s32 pan, s32 priority);
s32 func_00015560(s32 fx);

u8 *func_00014530(MusChannel *channel, u8 *cursor) {
    s32 tempo, scaled_tempo, i;
    MusChannel *other;
    tempo = (*cursor++ * 0x6000 / 120) / D_800B1814;
    scaled_tempo = (tempo * channel->unk98) >> 7;
    if (channel->unk78 != 0) {
        channel->unk9C = tempo;
    } else {
        other = D_800B180C;
        for (i = 0; i < D_800B1804; i++, other++) {
            if (other->unk74 == channel->unk74) {
                other->unkA8 = tempo;
                other->unk9C = scaled_tempo;
            }
        }
    }
    return cursor;
}

unsigned char *func_00014614(void *state, unsigned char *cursor)
{
    unsigned char value = *cursor;

    ((MusChannel *)state)->unkB2 = 0;
    ((MusChannel *)state)->unkB4 = value;
    return cursor + 1;
}

void *func_00014628(void *state, unsigned char *cursor)
{
    MusChannel *channel = state;
    u8 high_byte = *cursor++;
    u8 low_byte = *cursor++;

    channel->unkB4 = 0;
    channel->unkB2 = low_byte | (high_byte << 8);
    return cursor;
}

u8 *func_0001464c(MusChannel *channel, u8 *cursor)
{
    channel->vib_delay = *cursor++;
    channel->vib_speed = *cursor++;
    channel->vib_amount = (float)*cursor++ / D_800AE4B8;
    channel->vib_precalc = D_800AE4C0 / (float)channel->vib_speed;
    return cursor;
}

u8 *func_000146bc(MusChannel *channel, u8 *cursor)
{
    volatile u8 *speed = &channel->vib_speed;
    double rate;
    float amount;
    channel->vib_delay = *cursor++;
    *speed = *cursor++;
    rate = D_800AE4C8 / (float)*speed;
    amount = -(float)*cursor++;
    channel->vib_precalc = rate;
    channel->vib_amount = amount / D_800AE4D0;
    return cursor;
}

int func_00014730(void *state, int value)
{
    ((MusChannel *)state)->vib_speed = 0;
    ((MusChannel *)state)->unk68 = 0.0f;
    return value;
}

u8 *func_00014740(MusChannel *channel, u8 *cursor) {
    s32 length = *cursor++;
    if (length >= 0x80) {
        length &= 0x7F;
        length <<= 8;
        length |= *cursor++;
    }
    channel->length = length;
    return cursor;
}

int func_00014770(void *state, int value)
{
    ((MusChannel *)state)->unkB7 = 1;
    return value;
}

unsigned char *func_00014780(void *state, unsigned char *cursor)
{
    ((MusChannel *)state)->unkB9 = *cursor;
    return cursor + 1;
}

int func_00014790(void *state, int value)
{
    ((MusChannel *)state)->unkBA = 1;
    return value;
}

u8 *func_000147a0(MusChannel *channel, u8 *cursor)
{
    s32 value = *cursor++;
    float offset;
    if (value & 0x80) {
        value |= ~0xFF;
    }
    offset = (float)value / D_800AE4D8;
    channel->unk30 = channel->unk30 - channel->unk90 + offset;
    channel->unk90 = offset;
    return cursor;
}

int func_000147f8(void *state, int value)
{
    ((MusChannel *)state)->env = 1;
    return value;
}

int func_00014808(void *state, int value)
{
    ((MusChannel *)state)->env = 0;
    return value;
}

int func_00014814(void *state, int value)
{
    ((MusChannel *)state)->trigger = 1;
    return value;
}

int func_00014824(void *state, int value)
{
    ((MusChannel *)state)->trigger = 0;
    return value;
}

u8 *func_00014830(MusChannel *channel, u8 *cursor) {
    s32 i = channel->depth;
    channel->loopcount[i] = *cursor++;
    channel->loopptr[i] = cursor;
    channel->loopvol[i] = channel->pvolume;
    channel->looppb[i] = channel->ppitchbend;
    channel->loopBC[i] = channel->unkBC;
    channel->loop70[i] = channel->unk70;
    channel->loopA2[i] = channel->unkA2;
    channel->loopA4[i] = channel->unkA4;
    channel->depth++;
    return cursor;
}

u8 *func_0001489c(MusChannel *channel, u8 *cursor) {
    s32 i = channel->depth - 1;
    if (channel->loopcount[i] != 0xFF) {
        if (--channel->loopcount[i] == 0) {
            channel->depth = i;
            i = -1;
        }
    }
    if (i >= 0) {
        cursor = channel->loopptr[i];
        channel->pvolume = channel->loopvol[i];
        channel->ppitchbend = channel->looppb[i];
        channel->unkBC = channel->loopBC[i];
        channel->unk70 = channel->loop70[i];
        channel->unkA2 = channel->loopA2[i];
        channel->unkA4 = channel->loopA4[i];
        channel->unk24 = channel->unk70 * channel->unk6C;
    }
    return cursor;
}

u8 *func_00014938(MusChannel *channel, u8 *cursor) {
    channel->unkD8 = *cursor++;
    channel->wobble = *cursor++;
    channel->unkCF = *cursor++;
    return cursor;
}

int func_00014960(void *state, int value)
{
    ((MusChannel *)state)->wobble = 0;
    return value;
}

int func_0001496c(void *state, int value)
{
    ((MusChannel *)state)->velon = 1;
    return value;
}

int func_0001497c(void *state, int value)
{
    ((MusChannel *)state)->velon = 0;
    return value;
}

unsigned char *func_00014988(void *state, unsigned char *cursor)
{
    unsigned char value = *cursor;

    ((MusChannel *)state)->velon = 0;
    ((MusChannel *)state)->unkD3 = value;
    return cursor + 1;
}

unsigned char *func_0001499c(void *state, unsigned char *cursor)
{
    ((MusChannel *)state)->unkBD = *cursor >> 1;
    return cursor + 1;
}

int func_000149b0(int unused, int value)
{
    return value + 2;
}

u8 *func_000149b8(MusChannel *channel, u8 *cursor) {
    s32 drum_index = *cursor++;
    if (drum_index >= 0x80) {
        drum_index &= 0x7F;
        drum_index <<= 8;
        drum_index |= *cursor++;
    }
    channel->unk84 = (s32)&((MusSong *)channel->unk74)->drums[drum_index];
    return cursor;
}

int func_00014a00(void *state, int value)
{
    ((MusChannel *)state)->unk84 = 0;
    return value;
}

int func_00014a0c(int unused, int value)
{
    return value + 1;
}

u8 *func_00014a14(MusChannel *channel, u8 *cursor)
{
    u32 channel_offset;
    u32 track_offset;

    channel_offset = *cursor++ << 8;
    channel_offset += *cursor++;
    track_offset = *cursor++ << 8;
    track_offset += *cursor++;
    channel->unkA2 = 1;
    channel->pvolume = channel->pvolumebase + track_offset;
    track_offset = *cursor++ << 8;
    track_offset += *cursor++;
    channel->unkA4 = 1;
    channel->ppitchbend = channel->ppitchbendbase + track_offset;
    return channel->pbase + channel_offset;
}

unsigned char *func_00014a84(void *state, unsigned char *cursor)
{
    ((MusChannel *)state)->unkCA = *cursor;
    return cursor + 1;
}

u8 *func_00014a94(MusChannel *channel, u8 *cursor) {
    channel->unkB9 = func_00013aa4(*cursor++);
    channel->unkB9 += *cursor++;
    return cursor;
}

u8 *func_00014ae4(MusChannel *channel, u8 *cursor) {
    channel->unkBC = func_00013aa4(*cursor++);
    channel->unkBC += *cursor++;
    return cursor;
}

u8 *func_00014b34(MusChannel *channel, u8 *cursor) {
    channel->unkBD = func_00013aa4(*cursor++);
    channel->unkBD += *cursor++;
    return cursor;
}

unsigned char *func_00014b84(void *state, unsigned char *cursor)
{
    ((MusChannel *)state)->unkBC = *cursor;
    return cursor + 1;
}

u8 *func_00014b94(MusChannel *channel, u8 *cursor) {
    s32 number = *cursor++;
    s32 handle, i;
    MusChannel *other;
    if (number >= 0x80) {
        number = ((number & 0x7F) << 8) + *cursor++;
    }
    channel->unk48++;
    handle = func_00013f24(channel->unk78, number, channel->unk9E, channel->unkB0, channel->unk48);
    channel->unk48--;
    if (handle != 0) {
        other = D_800B180C;
        for (i = 0; i < D_800B1804; i++, other++) {
            if (other->handle == handle) {
                other->handle = channel->handle;
                other->unk7C = channel->unk7C;
            }
        }
    }
    return cursor;
}

void *func_00014c64(void *state, unsigned char *cursor) {
    MusChannel *channel = state;
    float scaled = (float)((double)(float)*cursor * D_800AE4E0);

    channel->unk6C = scaled;
    channel->unk24 = channel->unk70 * scaled;
    return cursor + 1;
}

unsigned char *func_00014ca0(void *state, unsigned char *cursor)
{
    ((MusChannel *)state)->unkD4 = *cursor;
    return cursor + 1;
}

u8 *func_00014cb0(MusChannel *channel, u8 *cursor) {
    s32 fx = *cursor++;
    if (D_800B1830 == 1) {
        func_00015560(fx);
    }
    return cursor;
}

u8 *func_00014cf4(MusChannel *channel, u8 *cursor) {
    s32 value = *cursor++;
    s32 length = *cursor++;
    if (length & 0x80) {
        length = ((length & 0x7F) << 8) | *cursor++;
    }
    if ((channel->unk00 & 3) == 2 && D_800B1840 != 0) {
        ((void (*)(s32, s32))D_800B1840)(channel->handle, value);
    }
    return cursor;
}

int func_00014d64(void *state, int value)
{
    ((MusChannel *)state)->length = 0;
    return value;
}
