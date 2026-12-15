#include "common/mus_bank.h"
#include "common/mus_channel.h"
#include "common/mus_config.h"
#include "common/mus_voice.h"
#include "game/mus_task_message.h"
#include "game/sound_mix_calls.h"

typedef struct {
    u8 attack_ticks, attack_level;
    u8 decay_ticks, decay_level;
    u8 release_ticks, release_level;
    u8 hold_ticks;
} MusEnvelope;

typedef struct {
    s16 priority;
    s16 fxBus;
    u8 unityPitch;
} ALVoiceConfig;

typedef struct ALPlayer_s {
    struct ALPlayer_s *next;
    void *clientData;
    s32 (*handler)(void *);
    s32 callTime;
    s32 samplesLeft;
} ALPlayer;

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

typedef struct {
    u8 type;
    s32 value;
} MusCommand;

extern const double D_800AE410;
extern MusTaskCallbacks *D_800A9B8C;
extern s32 D_800B1818;
extern u16 D_800B181C;
extern u16 D_800B181E;
extern void *D_800B1828;
extern MusBank *D_800B182C;

ALPlayer D_800B17F0;
s32 D_800B1834;
MusFxBank *D_800B1838;
MusFxBank *D_800B183C;

extern s32 D_800B1840;
extern s32 D_800B1804;
extern MusChannel *D_800B180C;
extern MusChannel *D_800B1810;
extern s32 D_800B1814;
extern s32 osTvType;
extern s32 D_800C4B48;
extern u32 D_800E7A14;
extern s32 D_800B1820;
extern s32 D_800B1824;
extern u8 *(*D_800A98B0[])(MusChannel *channel, u8 *ptr);
extern s32 D_800B1830;

void *func_00015edc(s32 size);
void func_00012530(s32 count);
s32 func_000126ac(void *player);
void func_00015e90(u8 *heap, s32 length);
void func_00015a20(void *sched);
void func_00018400(ALPlayer *player);
s32 func_00018450(N_ALVoice *voice, ALVoiceConfig *voice_config);
s32 func_00015f0c(void);
void func_00013b38(MusChannel *channel);
s32 func_000140cc(MusSong *song);
void func_00013664(MusChannel *channel);
s32 func_00013f24(MusFxBank *bank, s32 number, s32 volume, s32 pan, s32 priority);
s32 func_00013e74(MusChannel *channel, MusFxBank *bank, s32 number, s32 volume, s32 pan, s32 priority);
void func_0001390c(MusBank *pbank, u8 *wbank);
s32 func_00012614(MusCommand *cmd);

void func_000121b4(MusBank *bank, u8 *wbank);
static void func_000122c8(s32 handle);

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

void func_0001163c(MusConfig *config) {
    s32 i;
    ALVoiceConfig voice_config;
    D_800C4B48 = config->diskrom_handle;
    D_800E7A14 = config->control_flag;
    D_800B1804 = config->channels + 4;
    if (osTvType == 0) {
        D_800B1814 = 50;
    } else {
        D_800B1814 = 60;
    }
    D_800B1818 = 1000000 / D_800B1814;
    func_00015e90(config->heap, config->heap_length);
    func_00015a20(config->sched);
    D_800B1808 = func_00015edc((D_800B1804 - 4) * sizeof(*D_800B1808));
    D_800B180C = func_00015edc(D_800B1804 * sizeof(MusChannel));
    D_800B1810 = D_800B180C + 4;
    func_00012530(config->fifo_length);
    D_800B1828 = 0;
    D_800B182C = 0;
    if (config->ptr != 0 && config->wbk != 0) {
        func_000121b4(config->ptr, config->wbk);
    }
    D_800B183C = 0;
    D_800B1838 = 0;
    if (config->default_fxbank != 0) {
        func_0001237c(config->default_fxbank);
    }
    D_800B1840 = 0;
    D_800B1834 = 2;
    func_00015bd0(config, D_800B1814, 2);
    func_000118c4(3, 0x7FFF);
    D_800B1820 = 1;
    D_800B1824 = 0x12345678;
    D_800B17F0.next = 0;
    D_800B17F0.handler = func_000126ac;
    D_800B17F0.clientData = &D_800B17F0;
    func_00018400(&D_800B17F0);
    for (i = 0; i < D_800B1804; i++) {
        D_800B180C[i].unkC9 = 0;
        func_00013b38(&D_800B180C[i]);
        voice_config.unityPitch = 0;
        voice_config.priority = config->thread_priority;
        voice_config.fxBus = 0;
        if (i >= 4) {
            func_00018450(&D_800B1808[i - 4], &voice_config);
        }
    }
    func_00015f0c();
}

void func_000118c4(int flags, int volume) {
    if (flags & 1) {
        D_800B181C = volume;
    }
    if (flags & 2) {
        D_800B181E = volume;
    }
}

s32 func_000118f0(void *addr) {
    s32 handle = func_000140cc(addr);
    func_000122c8(handle);
    return handle;
}

s32 func_00011920(MusSong *song, s32 marker) {
    s32 handle = func_000140cc(song);
    s32 i;
    MusChannel *channel = D_800B180C;
    u8 *cursor;
    u8 command, velocity, first_byte;
    u8 *duration_bytes;
    s32 duration;
    for (i = 0; i < D_800B1804; i++, channel++) {
        if (channel->handle != handle || channel->unk74 != song || channel->unk04 == 0) {
            continue;
        }
    next:
            cursor = (u8 *)channel->unk04;
            command = *cursor;
            if (command >= 0x80) {
                if (command == 0xAB && cursor[1] == marker) {
                    goto found;
                }
                channel->unk04 = (s32)D_800A98B0[command & 0x7F](channel, cursor + 1);
            } else {
                channel->unk04 = (s32)(cursor + 1);
                if (channel->velon) {
                    channel->unk04 = (s32)(cursor + 2);
                    velocity = cursor[1];
                    channel->unkBB = velocity;
                    if (velocity >= 0x80) {
                        channel->unkBB = velocity & 0x7F;
                        channel->velon = 0;
                        channel->unkD3 = channel->unkBB;
                    }
                } else {
                    channel->unkBB = channel->unkD3;
                }
                if (channel->length != 0 && channel->unkB7 == 0) {
                    channel->unk9A = channel->length;
                } else {
                    channel->unkB7 = 0;
                    duration_bytes = (u8 *)channel->unk04;
                    channel->unk04 = (s32)(duration_bytes + 1);
                    first_byte = duration_bytes[0];
                    if (first_byte < 0x80) {
                        channel->unk9A = first_byte;
                    } else {
                        channel->unk04 = (s32)(duration_bytes + 2);
                        channel->unk9A = duration_bytes[1] + ((first_byte & 0x7F) << 8);
                    }
                }
                channel->unk0C += channel->unk9A << 8;
            }
        if (channel->unk04 != 0) {
            goto next;
        }
    found:
        channel->unk3C = channel->unk0C;
        if (channel->unk04 != 0) {
            cursor = (u8 *)channel->unk04 + 2;
            duration = *cursor++;
            if (duration >= 0x80) {
                duration &= 0x7F;
                duration <<= 8;
                duration |= *cursor++;
            }
            channel->unkAA = 0;
            channel->unk9A = duration;
            channel->unk04 = (s32)cursor;
            channel->unk0C -= duration << 8;
        }
        channel->unk40 = channel->unk0C;
        if (channel->pvolume != 0) {
            func_000135a0(channel);
        }
        if (channel->ppitchbend != 0) {
            func_00013664(channel);
        }
    }
    func_000122c8(handle);
    return handle;
}

s32 func_00011b70(s32 number) {
    MusFxBank *bank = D_800B183C;
    s32 ret;
    if (bank != 0) {
        D_800B183C = 0;
    } else {
        bank = D_800B1838;
        if (bank == 0) {
            D_800B1828 = 0;
            return 0;
        }
    }
    if (D_800B1828 == 0) {
        D_800B1828 = bank->ptrbank;
    }
    ret = func_00013f24(bank, number, 0x80, 0x80, -1);
    D_800B1828 = 0;
    return ret;
}

s32 func_00011bf0(s32 number, s32 volume, s32 pan, s32 restartflag, s32 priority) {
    MusFxBank *bank;
    MusFxBank *next = D_800B183C;
    MusChannel *channel;
    s32 i;
    s32 ret;
    if (next != 0) {
        bank = next;
        D_800B183C = 0;
    } else {
        bank = D_800B1838;
        if (bank == 0) {
            D_800B1828 = 0;
            return 0;
        }
    }
    if (D_800B1828 == 0) {
        D_800B1828 = bank->ptrbank;
    }
    if (restartflag) {
        channel = D_800B1810;
        for (i = 4; i < D_800B1804; i++, channel++) {
            if (channel->unkA6 == number && channel->unk78 == bank) {
                if (priority == -1) {
                    priority = bank->entries[number].unk4;
                }
                ret = func_00013e74(channel, bank, number, volume, pan, priority);
                D_800B1828 = 0;
                return ret;
            }
        }
    }
    ret = func_00013f24(bank, number, volume, pan, priority);
    D_800B1828 = 0;
    return ret;
}

void func_00011d08(u32 flags, s32 speed) {
    s32 i;
    s32 nonzero_speed;
    MusChannel *channel;
    nonzero_speed = speed;
    if (nonzero_speed == 0) {
        nonzero_speed = 1;
    }
    channel = D_800B180C;
    for (i = 0; i < D_800B1804; i++, channel++) {
        if ((channel->unk78 != 0 && (flags & 1)) || (channel->unk78 == 0 && (flags & 2))) {
            if (channel->unk04 != 0 && channel->unk10 == -1) {
                if (channel->unk00 & 1) {
                    channel->unk1C = 1;
                    channel->unk10 = 0;
                    channel->unk00 &= ~1;
                } else {
                    channel->unk1C = nonzero_speed;
                    channel->unk10 = speed;
                }
            }
        }
    }
}

s32 func_00011dd4(u32 flags) {
    s32 i;
    s32 count = 0;
    MusChannel *channel = D_800B180C;
    for (i = 0; i < D_800B1804; i++, channel++) {
        if (channel->unk04 != 0) {
            if ((channel->unk78 != 0 && (flags & 1)) || (channel->unk78 == 0 && (flags & 2))) {
                count++;
            }
        }
    }
    return count;
}

s32 func_00011e54(s32 handle, s32 speed) {
    MusChannel *channel;
    s32 i, count;
    s32 nonzero_speed;
    if (handle == 0) {
        return 0;
    }
    nonzero_speed = speed;
    if (nonzero_speed == 0) {
        nonzero_speed = 1;
    }
    for (i = 0, count = 0, channel = D_800B180C; i < D_800B1804; i++, channel++) {
        if (channel->handle == handle && channel->unk10 == -1) {
            if (channel->unk00 & 1) {
                channel->unk1C = 1;
                channel->unk10 = 0;
                channel->unk00 &= ~1;
            } else {
                channel->unk1C = nonzero_speed;
                channel->unk10 = speed;
            }
            count++;
        }
    }
    return count;
}

s32 func_00011f08(s32 handle) {
    MusChannel *channel;
    s32 i, count;
    if (handle == 0) {
        return 0;
    }
    for (i = 0, count = 0, channel = D_800B180C; i < D_800B1804; i++, channel++) {
        if (channel->handle == handle) {
            count++;
        }
    }
    return count;
}

s32 func_00011f60(s32 handle, s32 value) {
    s32 i, count;
    MusChannel *channel;
    if (handle == 0) {
        return 0;
    }
    count = 0;
    channel = D_800B180C;
    for (i = 0; i < D_800B1804; i++, channel++) {
        if (channel->handle == handle) {
            channel->unk9E = value;
            count++;
        }
    }
    return count;
}

s32 func_00011fc0(s32 handle, s32 value) {
    s32 i, count;
    MusChannel *channel;
    if (handle == 0) {
        return 0;
    }
    count = 0;
    channel = D_800B180C;
    for (i = 0; i < D_800B1804; i++, channel++) {
        if (channel->handle == handle) {
            count++;
            channel->unkB0 = value;
            channel->unkBE = 0xFF;
        }
    }
    return count;
}

s32 func_00012030(s32 handle, f32 value) {
    s32 i, count;
    MusChannel *channel;
    if (handle == 0) {
        return 0;
    }
    count = 0;
    channel = D_800B180C;
    for (i = 0; i < D_800B1804; i++, channel++) {
        if (channel->handle == handle) {
            channel->unk30 = value + channel->unk90;
            count++;
        }
    }
    return count;
}

s32 func_000120a0(s32 handle, s32 tempo) {
    s32 i, count;
    MusChannel *channel;
    if (handle == 0) {
        return 0;
    }
    if (tempo <= 0) {
        tempo = 1;
    } else if (tempo > 0x100) {
        tempo = 0x100;
    }
    count = 0;
    channel = D_800B180C;
    for (i = 0; i < D_800B1804; i++, channel++) {
        if (channel->handle == handle) {
            count++;
            channel->unk98 = tempo;
            channel->unk9C = (channel->unkA8 * tempo) >> 7;
        }
    }
    return count;
}

s32 func_0001212c(s32 handle, s32 pan) {
    s32 i, count;
    MusChannel *channel;
    if (handle == 0) {
        return 0;
    }
    if (pan < 0) {
        pan = 0;
    } else if (pan >= 0x80) {
        pan = 0x7F;
    }
    count = 0;
    channel = D_800B180C;
    for (i = 0; i < D_800B1804; i++, channel++) {
        if (channel->handle == handle) {
            count++;
            channel->unkCB = pan;
            channel->unkCC = 0xFF;
        }
    }
    return count;
}

void func_000121b4(MusBank *bank, u8 *wbank) {
    func_0001390c(bank, wbank);
    if (D_800B182C == 0) {
        D_800B182C = bank;
    }
}

MusBank *func_000121f0(MusBank *bank) {
    if (bank != 0 && bank->flags < 0) {
        D_800B1828 = bank;
    }
    return D_800B1828;
}

void func_00012218(MusBank *bank) {
    if (bank != 0 && bank->flags < 0) {
        D_800B182C = bank;
    }
}

int func_0001223c(void)
{
    return (int)D_800B182C;
}

s32 func_00012248(s32 handle) {
    s32 i;
    MusChannel *channel;
    if (handle == 0) {
        return 0;
    }
    channel = D_800B180C;
    for (i = 0; i < D_800B1804; i++, channel++) {
        if (channel->handle == handle) {
            return channel->unk7C;
        }
    }
    return 0;
}

void func_000122a4(s32 handle) {
    MusCommand cmd;
    cmd.type = 0;
    cmd.value = handle;
    func_00012614(&cmd);
}

static void func_000122c8(s32 handle) {
    MusCommand cmd;
    cmd.type = 1;
    cmd.value = handle;
    func_00012614(&cmd);
}

inline s32 func_000122f0(s32 type) {
    MusCommand cmd;
    cmd.type = 2;
    cmd.value = type;
    D_800B1834 = type;
    return func_00012614(&cmd);
}

void func_00012320(s32 type) {
    s32 ok = 1;
    if (type == 0) {
        ok = func_000122f0(D_800B1834);
    }
    if (ok) {
        D_800B1830 = type;
    }
}

void func_0001237c(MusFxBank *bank)
{
  u32 base = (u32) bank;
  s32 i;
  u32 new_var;
  if (bank->flags & 1)
  {
    return;
  }
  if (D_800B1838 == ((void *) 0))
  {
    D_800B1838 = bank;
  }
  bank->flags = 1;
  new_var = bank->unk14;
  bank->ptrbank = (void *) 0;
  i = new_var;
  bank->unk14 = base + i;
  for (i = 0; i < bank->unk00; i++)
  {
    bank->entries[i].ptr = base + bank->entries[i].ptr;
  }
}

int func_00012400(void *state)
{
    return *(int *)((unsigned char *)state + 4);
}

void func_00012408(int value)
{
    D_800B1838 = (MusFxBank *)value;
}

void func_00012414(int value)
{
    D_800B183C = (MusFxBank *)value;
}

int func_00012420(void)
{
    return (int)D_800B1838;
}

void func_0001242c(void *state, int value)
{
    *(int *)((unsigned char *)state + 0x10) = value;
}

int func_00012434(void *state)
{
    return *(int *)((unsigned char *)state + 0x10);
}

void func_0001243c(int value)
{
    D_800A9B8C = (MusTaskCallbacks *)value;
}

s32 func_00012448(s32 handle) {
    s32 i;
    MusChannel *channel;
    if (handle == 0) {
        return 0;
    }
    channel = D_800B180C;
    for (i = 0; i < D_800B1804; i++, channel++) {
        if (channel->handle == handle) {
            if (channel->unk74 != 0) {
                return ((MusSong *)channel->unk74)->unk08;
            }
            return ((MusSong *)channel->unk78)->unk08;
        }
    }
    return 0;
}

s32 func_000124ac(s32 handle) {
    s32 i;
    MusChannel *channel;
    if (handle == 0) {
        return 0;
    }
    channel = D_800B180C;
    for (i = 0; i < D_800B1804; i++, channel++) {
        if (channel->handle == handle) {
            if (channel->unk74 != 0) {
                return (s32)((MusSong *)channel->unk74)->wavetable;
            }
            return ((MusFxBank *)channel->unk78)->unk14;
        }
    }
    return 0;
}

void func_00012524(int value)
{
    D_800B1840 = value;
}
