/* Private sound sources. Libmus still owns note decoding and envelopes. */
#include "effect-state.h"

typedef struct {
    u32 flags, active;
    void *sample;
    u8 gap0C[0x44 - 12];
    u32 handle, priority;
    u8 gap4C[0x78 - 0x4c];
    u8 *bank;
    u32 unknown7C;
    u8 *cursor;
    u8 gap84[0xa0 - 0x84];
    u16 voice;
    u8 gapA2[0xbe - 0xa2], control, gapBF[0xcc - 0xbf], envelope;
    u8 gapCD[0x138 - 0xcd];
    u32 ordinal;
} MusicChannel;

typedef struct {
    MusicChannel channel;
    u8 reserved[12];
    u32 seed;
} SavedVoice;

typedef struct {
    u32 reserved, delay[2];
    struct {
        u32 key, ordinal;
    } mute[2];
    u32 source;
} SoundPart;

typedef struct {
    u32 signature, version, size, reserved;
    u32 kind, cue[2], voice[2], count, parts, silence, initialized;
    u8 padding[12];
    u8 bank[1];
} SoundSource;


/* Raw sample imports place the effects table after the sample header. */
typedef struct {
    u32 reserved[4], flags;
    u8 data[108], effects[1];
} SampleBank;

typedef struct {
    u32 reserved[3];
    u8 *data;
    u8 padding[48];
} SilentSample;

typedef struct {
    s16 anchor;
    u16 delay;
    s16 cue;
    u16 request;
    u32 offset;
    SoundSource *source;
} EffectAudioRow;

typedef struct {
    u32 signature, version, count;
    u8 reserved[20];
    EffectAudioRow rows[1];
} EffectAudio;

typedef struct {
    EffectAudioRow *row;
    int actor, context;
    u32 due;
} DelayedCue;
typedef struct {
    SoundSource *source;
    u32 due, side, reserved;
} PendingSound;
typedef struct {
    u32 handle, seed;
} SoundSeed;
typedef struct {
    u32 clock, count, reserved[2];
    DelayedCue cues[256];
    u32 tick, pending, padding[2];
    PendingSound sounds[256];
    SoundSeed seeds[128];
} AudioState;
typedef char AudioStateSize[sizeof(AudioState) == 9248 ? 1 : -1];
typedef char MusicChannelSize[sizeof(MusicChannel) == 0x13c ? 1 : -1];
extern AudioState lc_audio_state;
extern u32 mus_channel_count, mus_random_seed;
extern MusicChannel *mus_channels;
extern void *mus_default_bank, *mus_override_bank, *mus_sample_bank;
extern u8 mus_samples[];
extern void mus_init_samples(void *, u32);
extern void mus_init_effects(void *);
extern void mus_set_samples(void *, void *);
extern int mus_start_effect(void *, int, int, int, int);
int lc_original_edit_sound_frame(void *);
void lc_original_edit_sound_flush(void *, int);
void lc_original_edit_sound_decode(void *, int);

static u32 *sp_seed(u32 handle) {
    u32 i, j;
    SoundSeed *seed;
    for (i = 0; i < 128; ++i) {
        seed = &lc_audio_state.seeds[i];
        if (seed->handle == handle)
            return &seed->seed;
    }
    for (i = 0; i < 128; ++i) {
        seed = &lc_audio_state.seeds[i];
        for (j = 0; j < mus_channel_count; ++j)
            if (seed->handle && mus_channels[j].active && mus_channels[j].handle == seed->handle)
                break;
        if (j == mus_channel_count) {
            seed->handle = handle;
            seed->seed = mus_random_seed;
            return &seed->seed;
        }
    }
    return &mus_random_seed;
}
static int sp_magic(SoundSource *b) {
    return b && b->signature == 0x4c43534e && b->version == 0x44303031;
}
void lc_audio_submit(SoundSource *b, int side) {
    u32 n = lc_audio_state.pending, i;
    PendingSound *q;
    /* Duplicate submissions before a single audio update coalesce. */
    for (i = 0; i < n; ++i) {
        q = &lc_audio_state.sounds[i];
        if (q->source == b && q->side == side && q->due == lc_audio_state.tick)
            return;
    }
    if (n >= 256)
        return;
    q = &lc_audio_state.sounds[lc_audio_state.pending++];
    q->source = b;
    q->due = lc_audio_state.tick;
    q->side = side;
}
static void sp_init(SoundSource *b, u8 *fx, u8 *samples) {
    void *old = mus_default_bank, *one = mus_override_bank, *ptr = mus_sample_bank;
    if (!b->initialized) {
        if (b->silence) {
            SilentSample *sample = (SilentSample *)((u8 *)b + b->silence);
            sample->data = (u8 *)(sample + 1);
        }
        mus_init_effects(fx);
        mus_set_samples(fx, samples);
        b->initialized = 1;
    }
    mus_default_bank = old;
    mus_override_bank = one;
    mus_sample_bank = ptr;
}
static void sp_start(SoundSource *b, int side) {
    u32 kind = b->kind, i, j, handle, flags, priority;
    u8 *fx;
    SavedVoice *state;
    MusicChannel *channel;
    SoundPart *parts;
    if (kind == 2) {
        fx = ((SampleBank *)b->bank)->effects;
        if (!b->initialized)
            mus_init_samples(b->bank, 0);
        sp_init(b, fx, b->bank);
        mus_start_effect(fx, 0, 128, 128, -1);
    } else if (kind == 0 || kind == 1 || kind == 3) {
        fx = b->bank;
        sp_init(b, fx, mus_samples);
        handle = mus_start_effect(fx, kind == 1 ? 0 : b->cue[!side], 128, 128, -1);
        if (handle && kind == 0)
            *sp_seed(handle) = mus_random_seed;
        if (kind == 1 && handle) {
            state = (SavedVoice *)((u8 *)b + b->voice[!side]);
            *sp_seed(handle) = state->seed;
            for (i = 0; i < mus_channel_count; ++i) {
                channel = &mus_channels[i];
                if (channel->handle != handle || channel->bank != fx)
                    continue;
                flags = channel->flags;
                priority = channel->priority;
                for (j = 0; j < sizeof(*channel); ++j)
                    ((u8 *)channel)[j] = ((u8 *)&state->channel)[j];
                channel->flags = flags;
                channel->handle = handle;
                channel->priority = priority;
                channel->bank = fx;
                channel->voice = 65535;
                channel->control = channel->envelope = 255;
                channel->ordinal = 0;
            }
        }
    }
    parts = (SoundPart *)((u8 *)b + b->parts);
    for (i = 0; i < b->count; ++i) {
        PendingSound *q;
        u32 delay = parts[i].delay[!side];
        if (!parts[i].source || lc_audio_state.pending >= 256 || delay == 0xffffffff)
            continue;
        q = &lc_audio_state.sounds[lc_audio_state.pending++];
        q->source = (SoundSource *)((u8 *)b + parts[i].source);
        q->due = lc_audio_state.tick + delay;
        q->side = side;
    }
}
static SoundSource *channel_source(MusicChannel *channel) {
    const u32 offset = (u32)&((SoundSource *)0)->bank;
    return channel->bank ? (SoundSource *)(channel->bank - offset) : 0;
}
void lc_attack_edit_sound_decode(MusicChannel *channel, int voice) {
    SoundSource *b = channel_source(channel);
    u32 old, *seed;
    if (sp_magic(b) && (b->kind == 0 || b->kind == 1)) {
        seed = sp_seed(channel->handle);
        old = mus_random_seed;
        mus_random_seed = *seed;
        lc_original_edit_sound_decode(channel, voice);
        *seed = mus_random_seed;
        mus_random_seed = old;
    } else
        lc_original_edit_sound_decode(channel, voice);
}
int lc_attack_edit_sound_frame(void *client) {
    u32 i = 0, j;
    int interval;
    while (i < lc_audio_state.pending) {
        PendingSound sound = lc_audio_state.sounds[i];
        if (sound.due > lc_audio_state.tick) {
            ++i;
            continue;
        }
        --lc_audio_state.pending;
        for (j = i; j < lc_audio_state.pending; ++j)
            lc_audio_state.sounds[j] = lc_audio_state.sounds[j + 1];
        sp_start(sound.source, sound.side);
    }
    /* alAudioFrame consumes the original scheduler delay in microseconds. */
    interval = lc_original_edit_sound_frame(client);
    ++lc_audio_state.tick;
    return interval;
}
void lc_attack_edit_sound_flush(MusicChannel *channel, int voice) {
    SoundSource *b = channel_source(channel);
    u32 ordinal, key, i;
    int mute = 0;
    if (channel->sample && sp_magic(b)) {
        ordinal = ++channel->ordinal;
        if (b->kind == 1)
            mute = ordinal > 1;
        else if (b->kind == 3) {
            SoundPart *parts = (SoundPart *)((u8 *)b + b->parts);
            key = channel->cursor - channel->bank;
            for (i = 0; i < b->count; ++i) {
                if ((parts[i].mute[0].key == key && parts[i].mute[0].ordinal == ordinal) ||
                    (parts[i].mute[1].key == key && parts[i].mute[1].ordinal == ordinal))
                    mute = 1;
            }
        }
        if (mute)
            channel->sample = (u8 *)b + b->silence;
    }
    lc_original_edit_sound_flush(channel, voice);
}
