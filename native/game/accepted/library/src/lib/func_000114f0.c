#include "common/mus_channel.h"

typedef struct {
    u8 prefix[0x18];
    u8 *envelopes;
} MusSong;

extern const double D_800AE410;

typedef struct {
    u8 attack_ticks, attack_level;
    u8 decay_ticks, decay_level;
    u8 release_ticks, release_level;
    u8 hold_ticks;
} MusEnvelope;

u8 *func_000114f0(MusChannel *channel, u8 *cursor)
{
    s32 index = *cursor++;
    MusEnvelope *envelope;
    u8 *field;
    u32 address;
    s32 duration, level;

    if (index & 0x80) {
        index &= 0x7F;
        index <<= 8;
        index |= *cursor++;
    }
    address = (index * sizeof(MusEnvelope)) + (u32)((MusSong *)channel->unk74)->envelopes;
    /* KMC keeps the record base across the zero-duration branch. */
    field = (u8 *)address;
    envelope = (MusEnvelope *)field;
    duration = *(const u8 *)envelope;
    if (duration == 0) {
        duration = 1;
    }
    envelope = (MusEnvelope *)address;
    channel->unkBF = duration;
    channel->unk64 = 0x400 / duration;
    channel->unkC0 = envelope->attack_level;

    duration = envelope->decay_ticks;
    channel->unkC6 = duration;
    level = envelope->decay_level;
    channel->unkC1 = level;
    channel->unk58 = (D_800AE410 / (float)duration) * (float)(level - channel->unkC0);

    duration = envelope->release_ticks;
    channel->unkC7 = duration;
    level = envelope->release_level;
    channel->unkC2 = level;
    channel->unk5C = (D_800AE410 / (float)duration) * (float)(level - channel->unkC1);

    duration = envelope->hold_ticks;
    channel->unkC8 = duration;
    channel->unk60 = D_800AE410 / (float)duration;
    return cursor;
}
