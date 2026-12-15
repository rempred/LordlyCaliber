#include "common/mus_voice.h"
#include "common/mus_channel.h"
#include "common/mus_bank.h"

typedef struct {
    u8 type;
    s32 value;
} MusCommand;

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

s32 D_800B1844;
s32 D_800B1848;
s32 D_800B184C;
MusCommand *D_800B1850;

extern s32 D_800B1818;
extern s32 D_800B1804;
extern MusChannel *D_800B180C;
extern u8 *(*D_800A98B0[])(MusChannel *, u8 *);
extern const double D_800AE418;
extern u16 D_800B181C;
extern u16 D_800B181E;
extern const double D_800AE420;
extern const double D_800AE428;
extern const double D_800AE430;
extern const double D_800AE438;
extern const double D_800AE440;
extern const double D_800AE448;
extern const double D_800AE450;
extern const double D_800AE458;
extern const double D_800AE460;
extern const double D_800AE468;
extern const double D_800AE470;
extern const double D_800AE478;
extern const double D_800AE480;
extern const double D_800AE488;
extern const double D_800AE490;
extern const double D_800AE498;
extern const double D_800AE4A0;
extern const double D_800AE4A8;
extern s32 D_800B1824;
extern s32 D_800B1814;
extern void *D_800B1828;
extern MusBank *D_800B182C;
extern MusChannel *D_800B1810;
extern s32 D_800B1820;
extern const double D_800AE4B0;

void *func_00015edc(s32 size);
s32 func_00015560(s32 fx);
void memmove(u8 *dst, const u8 *src, u32 n);
void func_00018640(N_ALVoice *voice, u8 value);
void func_00018780(N_ALVoice *voice, f32 pitch);
f32 sinf(f32);
void osWritebackDCacheAll(void);

static void func_0001299c(MusChannel *channel, s32 voice);
static void func_00012ee8(MusChannel *cp, s32 voice);
static void func_00012f64(MusChannel *cp, s32 voice);
static void func_000130b8(MusChannel *channel, s32 voice, f32 offset);
static void func_000131c4(MusChannel *cp);
static void func_00013234(MusChannel *cp);
static void func_00013410(MusChannel *channel);
static void func_0001342c(MusChannel *cp);
static f32 func_000134e4(MusChannel *cp);
static f32 func_0001353c(MusChannel *cp);
void func_00013664(MusChannel *channel);
static float sin_cos_approx(float value);
static inline void func_00013e3c(void *table, void *base, s32 n);
static void func_00014338(s32 handle, s32 and, s32 or);

void func_00012530(s32 n) {
    if (n < 0x40) {
        n = 0x40;
    } else if (n > 0x400) {
        n = 0x400;
    }
    D_800B1850 = func_00015edc(n * 8);
    D_800B184C = n;
    D_800B1848 = 0;
    D_800B1844 = 0;
}

static void func_00012594(MusCommand *cmd) {
    switch (cmd->type) {
        case 0:
            func_00014338(cmd->value, -2, 1);
            break;
        case 1:
            func_00014338(cmd->value, -2, 0);
            break;
        case 2:
            func_00015560(cmd->value);
            break;
    }
}

s32 func_00012614(MusCommand *cmd) {
    s32 next = (D_800B1848 + 1) % D_800B184C;
    if (next == D_800B1844) {
        return 0;
    }
    memmove((u8 *)(D_800B1850 + D_800B1848), (const u8 *)cmd, 8);
    D_800B1848 = next;
    return 1;
}

s32 func_000126ac(void *player) {
    s32 i;
    MusChannel *cp;
    f32 pitch;
    while (D_800B1844 != D_800B1848) {
        func_00012594(&D_800B1850[D_800B1844]);
        D_800B1844++;
        if (D_800B1844 == D_800B184C) {
            D_800B1844 = 0;
        }
    }
    for (i = -4, cp = D_800B180C; i < D_800B1804 - 4; i++, cp++) {
        if (cp->unk04 == 0) {
            continue;
        }
        if (cp->unk00 & 1) {
            continue;
        }
        if (cp->pdata != 0) {
            func_00012ee8(cp, i);
        }
        cp->unk0C += cp->unk9C;
        if (cp->unk9A != 0x7FFF) {
            while (cp->unk3C - cp->unk0C < 0) {
                if (cp->unk04 == 0) {
                    break;
                }
                func_0001299c(cp, i);
            }
            if (cp->unk04 == 0) {
                continue;
            }
        }
        if (cp->pvolume != 0 && cp->unk14 - cp->unk0C < 0) {
            func_000135a0(cp);
        }
        if (cp->ppitchbend != 0 && cp->unk18 - cp->unk0C < 0) {
            func_00013664(cp);
        }
        if (cp->unk10 != -1 && --cp->unk10 == -1) {
            cp->pvolume = 0;
            cp->ppitchbend = 0;
            cp->unk74 = 0;
            cp->unk78 = 0;
            cp->handle = 0;
            cp->pdata = 0;
            cp->unk04 = 0;
            if (cp->unkC9 != 0) {
                cp->unkC9 = 0;
                func_00018950(&D_800B1808[i]);
            }
        }
        if (cp->unkC9 != 0) {
            if (cp->unkC3 != 0) {
                func_00013234(cp);
            }
            if (cp->unkD4 != 0 && cp->unk94 - cp->unk0C < 0) {
                func_0001342c(cp);
            }
            pitch = cp->unk30;
            if (cp->vib_speed != 0) {
                pitch += func_0001353c(cp);
            }
            if (cp->wobble != 0) {
                pitch += func_000134e4(cp);
            }
            if (cp->pdata == 0) {
                func_000130b8(cp, i, pitch);
                func_00012f64(cp, i);
            }
        }
        cp->unkAA = (u32)(cp->unk0C - cp->unk40) >> 8;
    }
    return D_800B1818;
}

static void func_0001299c(MusChannel *channel, s32 voice)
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

static void func_00012ee8(MusChannel *cp, s32 voice) {
    if (cp->unkC9 != 0) {
        func_00018950(&D_800B1808[voice]);
    }
    cp->unkC9 = 1;
    func_000188c0(&D_800B1808[voice], cp->pdata);
    cp->pdata = 0;
}

static void func_00012f64(MusChannel *cp, s32 voice) {
    u32 v;
    v = (u32)(cp->unkBC * cp->unkC4 * cp->unkBB * cp->unk9E) >> 13;
    if (v > 0x7FFF) {
        v = 0x7FFF;
    }
    v *= (cp->unk78 == 0) ? D_800B181E : D_800B181C;
    v >>= 15;
    if (cp->unk10 != -1) {
        v = (v * cp->unk10) / (u32)cp->unk1C;
    }
    if (v != cp->unkA0) {
        cp->unkA0 = v;
        func_00018810(&D_800B1808[voice], v, D_800B1818);
    }
    v = ((cp->unkBD * cp->unkB0) >> 7) & 0x7F;
    if (v != cp->unkBE) {
        cp->unkBE = v;
        func_000186e0(&D_800B1808[voice], v);
    }
}

static void func_000130b8(MusChannel *channel, s32 voice, f32 offset)
{
    f32 pitch = channel->unk2C;
    if (channel->porta != 0) {
        if (channel->porta >= channel->unkAA) {
            pitch = channel->unk4C + ((pitch - channel->unk4C) / channel->porta) * channel->unkAA;
        }
        channel->unk50 = pitch;
    }
    pitch += offset + channel->unk24;
    if (pitch != channel->unk28) {
        channel->unk28 = pitch;
        pitch = sin_cos_approx((float)(pitch * D_800AE420));
        if (pitch > D_800AE428) {
            pitch = 2.0f;
            channel->unkBB = 0;
        }
        func_00018780(&D_800B1808[voice], pitch);
    }
}

static void func_000131c4(MusChannel *cp) {
    if (cp->unk9A != 0x7FFF) {
        if (cp->unkB2 != 0) {
            cp->unk54 = cp->unk40 + (cp->unkB2 << 8);
        } else {
            cp->unk54 = cp->unk3C - (cp->unkB4 << 8);
        }
    } else {
        cp->unk54 = cp->unk40 + 0x7FFFFFFF;
    }
    cp->unkC3 = 1;
    cp->unkC4 = cp->unkC0;
    cp->unkC5 = cp->unkBF;
}

static void func_00013234(MusChannel *cp) {
    u8 state;
    s32 t;
    if (cp->unk54 - cp->unk0C < 0 && cp->unkC3 < 4) {
        cp->unkC3 = 4;
        cp->unkC5 = 1;
        cp->unkCD = cp->unkC4;
    }
    state = cp->unkC3;
    cp->unkC5 = cp->unkBF;
    switch (state) {
        case 1:
            t = ((u32)(cp->unk0C - cp->unk40) >> 8) * cp->unk64 >> 10;
            if (t < cp->unkC6) {
                cp->unkC4 = cp->unkC0 + (s32)(cp->unk58 * t);
            } else {
                cp->unkC3 = state + 1;
                cp->unkC4 = cp->unkC1;
            }
            break;
        case 2:
            t = (((u32)(cp->unk0C - cp->unk40) >> 8) - cp->unkC6) * cp->unk64 >> 10;
            if (t < cp->unkC7) {
                cp->unkC4 = cp->unkC1 + (s32)(cp->unk5C * t);
            } else {
                cp->unkC3 = state + 1;
                cp->unkC4 = cp->unkC2;
            }
            break;
        case 3:
            break;
        case 4:
            t = ((u32)(cp->unk0C - cp->unk54) >> 8) * cp->unk64 >> 10;
            if (t < cp->unkC8) {
                cp->unkC4 = cp->unkCD - (s32)(cp->unk60 * t * cp->unkCD);
            } else {
                cp->unkC3 = state + 1;
                cp->unkC4 = 0;
            }
            break;
    }
}

static void func_00013410(MusChannel *channel) {
    channel->sweep_timer = 0;
    channel->unk94 = channel->unk40;
    channel->unkDA = channel->unkBD & 0x40;
}

static void func_0001342c(MusChannel *cp) {
    u32 t;
    do {
        t = cp->sweep_timer + cp->unkD4;
        cp->unk94 += 0x100;
        if (t < 0x40) {
            cp->sweep_timer = t;
        } else {
            cp->sweep_timer = t & 0x3F;
            t >>= 6;
            if (cp->unkDA == 0) {
                cp->unkBD += t;
                if (cp->unkBD >= 0x80) {
                    cp->unkBD = 0x7F;
                    cp->unkDA = 1;
                }
            } else {
                cp->unkBD -= t;
                if (cp->unkBD >= 0x80 || cp->unkBD == 0) {
                    cp->unkBD = 0;
                    cp->unkDA = 0;
                }
            }
        }
    } while (cp->unk94 - cp->unk0C < 0);
}

static f32 func_000134e4(MusChannel *cp) {
    if (--cp->unkD0 == 0) {
        if (cp->unkD1 == 0) {
            cp->unkD1 = cp->unkD8;
            cp->unkD0 = cp->wobble;
        } else {
            cp->unkD1 = 0;
            cp->unkD0 = cp->unkCF;
        }
    }
    return cp->unkD1;
}

static f32 func_0001353c(MusChannel *cp) {
    s32 t = cp->unkAA - cp->vib_delay;
    f32 r;
    if (t <= 0) {
        r = 0.0f;
    } else {
        r = cp->unk68 = sinf((f32)t * cp->vib_precalc) * cp->vib_amount;
    }
    return r;
}

void func_000135a0(MusChannel *channel)
{
    s32 wait_one;
    u16 wait_count;
    s32 elapsed;
    u8 *cursor_1;
    u8 *cursor_2;
    u8 *cursor_3;
    u8 opcode_byte;
    s32 high_bits;

    wait_one = 1;
    while (1) {
        elapsed = channel->unk14 + 0x100;
        wait_count = channel->unkA2 - 1;
        channel->unk14 = elapsed;
        channel->unkA2 = wait_count;
        if ((u16)wait_count == 0) {
            cursor_1 = channel->pvolume;
            channel->pvolume = cursor_1 + 1;
            opcode_byte = *cursor_1;
            if ((u32)opcode_byte >= 0x80) {
                channel->unkBC = opcode_byte & 0x7F;
                cursor_2 = channel->pvolume;
                channel->pvolume = cursor_2 + 1;
                opcode_byte = *cursor_2;
                if ((u32)opcode_byte >= 0x80) {
                    high_bits = (opcode_byte & 0x7F) << 8;
                    channel->unkA2 = high_bits;
                    cursor_3 = channel->pvolume;
                    channel->pvolume = cursor_3 + 1;
                    opcode_byte = *cursor_3;
                    high_bits = high_bits + 2;
                    channel->unkA2 = opcode_byte + high_bits;
                } else {
                    channel->unkA2 = opcode_byte + 2;
                }
            } else {
                channel->unkBC = opcode_byte;
                channel->unkA2 = wait_one;
            }
        }
        if (channel->unk14 - channel->unk0C >= 0) {
            return;
        }
    }
}

void func_00013664(MusChannel *channel)
{
    s32 single_tick;
    u16 wait_count;
    s32 elapsed;
    u8 *pitch_cursor;
    u8 *delay_cursor;
    u8 *long_delay_cursor;
    u8 opcode_byte;
    s32 high_bits;

    double center = D_800AE430;
    single_tick = 1;
    while (1) {
        elapsed = channel->unk18 + 0x100;
        wait_count = channel->unkA4 - 1;
        channel->unk18 = elapsed;
        channel->unkA4 = wait_count;
        if ((u16)wait_count == 0) {
            pitch_cursor = channel->ppitchbend;
            channel->ppitchbend = pitch_cursor + 1;
            opcode_byte = *pitch_cursor;
            if ((u32)opcode_byte >= 0x80) {
                channel->unk70 = (float)(opcode_byte & 0x7F) - center;
                channel->unk24 = channel->unk70 * channel->unk6C;
                delay_cursor = channel->ppitchbend;
                channel->ppitchbend = delay_cursor + 1;
                opcode_byte = *delay_cursor;
                if ((u32)opcode_byte >= 0x80) {
                    high_bits = (opcode_byte & 0x7F) << 8;
                    channel->unkA4 = high_bits;
                    long_delay_cursor = channel->ppitchbend;
                    channel->ppitchbend = long_delay_cursor + 1;
                    opcode_byte = *long_delay_cursor;
                    high_bits = high_bits + 2;
                    channel->unkA4 = opcode_byte + high_bits;
                } else {
                    channel->unkA4 = opcode_byte + 2;
                }
            } else {
                channel->unk70 = (float)opcode_byte - center;
                channel->unk24 = channel->unk70 * channel->unk6C;
                channel->unkA4 = single_tick;
            }
        }
        if (channel->unk18 - channel->unk0C >= 0) {
            return;
        }
    }
}

static inline float positive_curve(float value, float square)
{
    float fourth;
    double result;
    float cube, fifth, sixth;
    double linear, quadratic, cubic, quartic, quintic, sextic;
    linear = value * D_800AE470;
    quadratic = square * D_800AE478;
    cube = square * value;
    cubic = cube * D_800AE480;
    fourth = square * square;
    sixth = fourth * square;
    quartic = fourth * D_800AE488;
    sextic = sixth * D_800AE4A0;
    fifth = fourth * value;
    quintic = fifth * D_800AE498;
    result = linear;
    result += D_800AE490;
    result += quadratic;
    result += cubic;
    result += quartic;
    result += quintic;
    result += sextic;
    return result;
}

static float sin_cos_approx(float value)
{
    float square, fourth;
    if (value == 0.0f) {
        return 1.0f;
    }
    if (value > 0.0f) {
        square = value * value;
        return positive_curve(value, square);
    } else {
        value = -value;
        square = value * value;
        fourth = square * square;
        return D_800AE458 / (value * D_800AE438 + D_800AE458 + square * D_800AE440 +
                            (square * value) * D_800AE448 + fourth * D_800AE450 +
                            (fourth * value) * D_800AE460 + (fourth * square) * D_800AE468);
    }
}

static inline void relocate_wave(int index, MusWave *wave, u32 bank_base, MusBank *bank, u32 wave_base)
{
    if (wave->flags == 0) {
        u32 old_address = wave->base_u;

        if ((old_address & 0xFF000000u) != 0xFF000000u) {
            old_address += wave_base;
            wave->base_u = old_address;
        }
        bank->waves[index]->flags = 1;
        {
            MusWave *record = bank->waves[index];
            if (record->loop) {
                record->loop += bank_base;
            }
        }
        {
            MusWave *record = bank->waves[index];
            if (record->type == 0) {
                record->book += bank_base;
            }
        }
    }
}

void func_0001390c(MusBank *bank, u8 *waves)
{
    /* Space reserved below the saved registers in the 48-byte frame. */
    u8 frame_space[8];
    s32 index;
    MusBank *header;
    u32 bank_base;
    u8 *wave_base;

    (void)frame_space;
    bank_base = (u32)bank;
    wave_base = waves;
    header = bank;
    {
        u32 mask = 0x80000000U;
        s32 flags = header->flags;

        if (flags >= 0) {
            header->flags = mask | flags;
            func_00013e3c(&header->basenote, header, 3);
            func_00013e3c(header->waves, header, header->count);

            for (index = 0; index < header->count; index++) {
                float *detune = (float *)(header->detune + index * sizeof(float));
                u32 fraction = *(u8 *)detune;
                s32 signed_fraction;
                float signed_value;

                if (fraction & 0x80) {
                    signed_fraction = (s32)(fraction & 0xff) - 256;
                } else {
                    signed_fraction = fraction & 0xff;
                }
                signed_value = (float)signed_fraction;
                *detune = signed_value / D_800AE4A8;
                {
                    u8 key = header->basenote[index] - 48;
                    if (key & 0x80) {
                        signed_value = (key & 0xff) - 256;
                    } else {
                        signed_value = key & 0xff;
                    }
                    *detune += signed_value;
                }

                relocate_wave(index, header->waves[index], bank_base, header, (u32)wave_base);
            }
            osWritebackDCacheAll();
        }
    }
}

s32 func_00013aa4(s32 range) {
    s32 i;
    for (i = 0; i < 8; i++) {
        u32 t = D_800B1824 & 0x48000000;
        D_800B1824 <<= 1;
        if (t == 0x48000000 || t == 0x08000000) {
            D_800B1824 |= 1;
        }
    }
    return (f32)range * ((f32)D_800B1824 / 65536.0f / 65536.0f);
}

void func_00013b38(MusChannel *channel)
{
    u32 saved_c9 = channel->unkC9;
    u8 *byte = (u8 *)channel;
    u32 byte_count;
    s16 interval;

    channel->unk04 = 0;
    byte_count = 0;
    do {
        *byte++ = 0;
    } while (++byte_count < sizeof(*channel));
    channel->unkCC = 0xFF;
    channel->unkBE = 0xFF;
    interval = 0x6000 / D_800B1814;
    channel->unkD3 = 0x7F;
    channel->unkBC = 0x7F;
    channel->unkC1 = 0x7F;
    channel->unkA0 = 0xFFFF;
    channel->unkBD = 0x40;
    channel->unkBF = 1;
    channel->unkC7 = 0xFF;
    channel->unkC2 = 0x7F;
    channel->unkC6 = 1;
    channel->unkC8 = 15;
    channel->unk9A = 1;
    channel->unkA2 = 1;
    channel->unkA4 = 1;
    channel->unk10 = -1;
    channel->unk9E = 0x80;
    channel->unkB0 = 0x80;
    channel->unk98 = 0x80;
    channel->unk28 = 99.9f;
    channel->unk6C = 0.03125f;
    channel->unk58 = 1.0f;
    channel->unk5C = 1.0f / 255.0f;
    channel->unk60 = 1.0f / 15.0f;
    channel->unkA8 = interval;
    channel->unk9C = interval;
    channel->unk7C = (s32)(D_800B1828 ? D_800B1828 : D_800B182C);
    channel->unkC9 = saved_c9;
}

static s32 func_00013c74(MusSong *song, s32 index) {
    s32 i, best, low;
    MusChannel *cp;
    if (index < 0) {
        cp = D_800B180C;
        for (i = 0; i < 4; i++, cp++) {
            if (cp->unk04 == 0) {
                return i;
            }
        }
    }
    for (i = 4, cp = D_800B1810; i < D_800B1804; i++, cp++) {
        if (cp->unk04 == 0) {
            return i;
        }
    }
    for (i = 4, cp = D_800B1810, low = 0x7FFFFFFF, best = 3; i < D_800B1804; i++, cp++) {
        if (cp->unk78 != 0 && cp->unk48 <= low) {
            low = cp->unk48;
            best = i;
        }
    }
    if (best >= 4) {
        return best;
    }
    for (i = 4, cp = D_800B1810; i < D_800B1804; i++) {
        if (cp->unk78 == 0 && cp->unk74 != song) {
            return i;
        }
    }
    for (i = 4, cp = D_800B1810; i < D_800B1804; i++, cp++) {
        if (cp->unk74 == song && song->channels[index] == (u32)cp->pbase) {
            return i;
        }
    }
    return (index % (D_800B1804 - 4)) + 4;
}

static inline void func_00013e3c(void *table, void *base, s32 n) {
    u32 *p = table;
    u32 b = (u32)base;
    s32 i;
    for (i = 0; i < n; i++, p++) {
        if (*p != 0) {
            *p += b;
        }
    }
}

inline s32 func_00013e74(MusChannel *cp, MusFxBank *bank, s32 number, s32 volume, s32 pan, s32 priority) {
    func_00013b38(cp);
    cp->unkA6 = number;
    cp->unk78 = bank;
    cp->unk9E = volume;
    cp->unkB0 = pan;
    cp->handle = D_800B1820++;
    cp->unk48 = priority;
    if (bank->ptrbank != 0) {
        cp->unk7C = (s32)bank->ptrbank;
    }
    cp->unk04 = (s32)(cp->pbase = (u8 *)bank->entries[number].ptr);
    return cp->handle;
}

s32 func_00013f24(MusFxBank *bank, s32 number, s32 volume, s32 pan, s32 priority) {
    MusChannel *cp;
    MusChannel *found;
    s32 i, low;
    if (priority == -1) {
        priority = bank->entries[number].unk4;
    }
    low = priority + 1;
    for (i = 4, cp = D_800B1810; i < D_800B1804; i++, cp++) {
        if (cp->unk04 == 0) {
            return func_00013e74(cp, bank, number, volume, pan, priority);
        }
        if (cp->unk78 != 0 && cp->unk48 < low) {
            low = cp->unk48;
            found = cp;
        }
    }
    if (low < priority) {
        return func_00013e74(found, bank, number, volume, pan, priority);
    }
    return 0;
}

static inline void relocate_offsets(u32 base, s32 count, u32 *values)
{
    s32 i;
    u32 address = (u32)base;
    for (i = 0; i < count; ++i) {
        u32 offset = values[i];
        if (offset != 0) {
            values[i] = offset + address;
        }
    }
}

s32 func_000140cc(MusSong *song)
{
    s32 i, handle;
    u32 base = (u32)song;
    s32 count = song->count;
    MusChannel *channel;
    if (song->relocated == 0) {
        song->relocated = 1;
        relocate_offsets(base, 7, (u32 *)&song->channels);
        relocate_offsets(base, count, song->channels);
        relocate_offsets(base, count, song->volumes);
        relocate_offsets(base, count, song->pitchbends);
    }
    handle = D_800B1820++;
    channel = &D_800B180C[func_00013c74(song, -1)];
    func_00013b38(channel);
    channel->velon = 1;
    channel->unk74 = song;
    channel->unk00 |= 3;
    channel->unk04 = (s32)(channel->pbase = (u8 *)song->master);
    channel->handle = handle;
    for (i = 0; i < count; i++) {
        if (song->channels[i] != 0) {
            channel = &D_800B180C[func_00013c74(song, i)];
            func_00013b38(channel);
            channel->velon = 1;
            channel->unk74 = song;
            channel->unk00 |= 1;
            channel->pvolume = channel->pvolumebase = (u8 *)song->volumes[i];
            channel->ppitchbend = channel->ppitchbendbase = (u8 *)song->pitchbends[i];
            channel->unk04 = (s32)(channel->pbase = (u8 *)song->channels[i]);
            channel->handle = handle;
        }
    }
    D_800B1828 = 0;
    return handle;
}

static void func_00014338(s32 handle, s32 and, s32 or) {
    s32 i;
    MusChannel *cp = D_800B180C;
    for (i = 0; i < D_800B1804; i++, cp++) {
        if (cp->handle == handle) {
            cp->unk00 = (cp->unk00 & and) | or;
        }
    }
}

int func_0001438c(void *state) {
    MusChannel *channel = state;

    channel->pvolume = 0;
    channel->ppitchbend = 0;
    channel->unk74 = 0;
    channel->unk78 = 0;
    channel->handle = 0;
    channel->pdata = 0;
    return 0;
}

u8 *func_000143ac(MusChannel *cp, u8 *ptr) {
    u16 v = *ptr++;
    if (v & 0x80) {
        v = ((v & 0x7F) << 8) | *ptr++;
    }
    cp->unkAE = v;
    return ptr;
}

void *func_000143dc(void *state, unsigned char *cursor) {
    MusChannel *channel = state;
    u8 value = *cursor++;

    channel->porta = value;
    if (value != 0) {
        channel->unk50 = channel->unk2C;
    }
    return cursor;
}

int func_000143fc(void *state, int value)
{
    MusChannel *channel = state;

    channel->porta = 0;
    return value;
}

u8 *func_00014408(MusChannel *channel, u8 *cursor)
{
    u8 duration, level;
    duration = *cursor++;
    if (duration == 0) {
        duration = 1;
    }
    channel->unkBF = duration;
    channel->unk64 = 0x400 / duration;
    channel->unkC0 = *cursor++;
    duration = *cursor++;
    channel->unkC6 = duration;
    level = *cursor++;
    channel->unkC1 = level;
    channel->unk58 = (D_800AE4B0 / (float)duration) * (float)(level - channel->unkC0);
    duration = *cursor++;
    channel->unkC7 = duration;
    level = *cursor++;
    channel->unkC2 = level;
    channel->unk5C = (D_800AE4B0 / (float)duration) * (float)(level - channel->unkC1);
    duration = *cursor++;
    channel->unkC8 = duration;
    channel->unk60 = D_800AE4B0 / (float)duration;
    return cursor;
}
