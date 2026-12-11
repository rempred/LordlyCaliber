#include "common/mus_voice.h"

typedef struct {
    u32 w0, w1;
} Acmd;

/* A type 13 update uses all four payload words. */
typedef struct {
    ALParam *next;
    s32 delta;
    s16 type, unity;
    f32 ratio;
    s16 volume;
    u8 pan, mix;
    s32 duration;
    ALWaveTable *table;
} VoiceStart;

extern s16 D_800A9D40[];
s32 func_00016c38(void *filter, s32 id, void *value);
Acmd *func_00016cdc(void *filter, s16 *input, s16 *output, s32 samples, Acmd *commands);
s32 func_0001703c(s32 initial, s32 samples, s16 whole, u16 fraction);
void func_000174d8(void *filter, s32 id, void *value);
void func_00018dd4(int *node);
void func_00018e4c(N_PVoice *voice);

Acmd *func_000166c0(void *filter, s32 initial_offset, Acmd *start_commands)
{
    N_PVoice *voice = filter;
    s16 input, output;
    Acmd *commands = start_commands;
    s32 sample_offset = initial_offset;
    s32 remaining = 184;
    s32 previous, samples, delta;
    ALParam *completed, *other;
    ALParam *update;
    ALParam *next;

    output = 0;
    input = 0;
    while (voice->em_ctrlList) {
        update = voice->em_ctrlList;
        previous = sample_offset;
        sample_offset = update->delta;
        samples = ((sample_offset - previous + 92) / 184) * 184;
        if (samples == 0) {
            sample_offset = previous;
        }
        if (samples > remaining) break;
        switch (update->type) {
        case 13: {
            VoiceStart *start = (VoiceStart *)voice->em_ctrlList;
            s16 volume;
            if (start->unity) {
                voice->rs_upitch = 1;
            }
            func_000174d8(voice, 5, start->table);
            voice->em_motion = 1;
            voice->em_first = 1;
            voice->em_delta = 0;
            voice->em_segEnd = ((start->duration + 92) / 184) * 184;
            volume = start->volume;
            voice->em_volume = (volume * volume) >> 15;
            voice->em_pan = start->pan;
            voice->em_dryamt = D_800A9D40[start->mix];
            voice->em_wetamt = D_800A9D40[127 - start->mix];
            if (start->duration != 0) {
                voice->em_cvolL = 1;
                voice->em_cvolR = 1;
            } else {
                voice->em_cvolL = (voice->em_volume * D_800A9D40[voice->em_pan]) >> 15;
                voice->em_cvolR = (voice->em_volume * D_800A9D40[127 - voice->em_pan]) >> 15;
            }
            voice->rs_ratio = start->ratio;
            break;
        }
        case 11:
        case 12:
        case 16:
            commands = func_00016cdc(voice, &input, &output, samples, commands);
            delta = voice->em_delta;
            if (delta >= voice->em_segEnd) {
                voice->em_ltgt = (voice->em_volume * D_800A9D40[voice->em_pan]) >> 15;
                voice->em_rtgt = (voice->em_volume * D_800A9D40[127 - voice->em_pan]) >> 15;
                voice->em_delta = voice->em_segEnd;
                voice->em_cvolL = voice->em_ltgt;
                voice->em_cvolR = voice->em_rtgt;
            } else {
                voice->em_cvolL = func_0001703c(voice->em_cvolL, delta, voice->em_lratm, voice->em_lratl);
                voice->em_cvolR = func_0001703c(voice->em_cvolR, voice->em_delta, voice->em_rratm, voice->em_rratl);
            }
            if (voice->em_cvolL == 0) voice->em_cvolL = 1;
            if (voice->em_cvolR == 0) voice->em_cvolR = 1;
            if (voice->em_ctrlList->type == 12) {
                voice->em_pan = voice->em_ctrlList->data.i;
            }
            if (voice->em_ctrlList->type == 11) {
                s32 volume;
                voice->em_delta = 0;
                volume = voice->em_ctrlList->data.i;
                voice->em_volume = (volume * volume) >> 15;
                voice->em_segEnd = ((voice->em_ctrlList->moredata.i + 92) / 184) * 184;
            }
            if (voice->em_ctrlList->type == 16) {
                voice->em_dryamt = D_800A9D40[voice->em_ctrlList->data.i];
                voice->em_wetamt = D_800A9D40[127 - voice->em_ctrlList->data.i];
            }
            voice->em_first = 1;
            break;
        case 14: {
            ALParam *start = voice->em_ctrlList;
            if (start->unity) voice->rs_upitch = 1;
            func_000174d8(voice, 5, (void *)start->data.i);
            voice->em_motion = 1;
            break;
        }
        case 15:
            commands = func_00016cdc(voice, &input, &output, samples, commands);
            func_00016c38(voice, 4, 0);
            break;
        case 0: {
            ALParam *release = voice->em_ctrlList;
            ((N_PVoice *)release->data.i)->offset = 0;
            func_00018e4c((N_PVoice *)release->data.i);
            break;
        }
        case 7:
            commands = func_00016cdc(voice, &input, &output, samples, commands);
            voice->rs_ratio = voice->em_ctrlList->data.f;
            break;
        case 8:
            commands = func_00016cdc(voice, &input, &output, samples, commands);
            voice->rs_upitch = 1;
            break;
        case 5:
            commands = func_00016cdc(voice, &input, &output, samples, commands);
            func_000174d8(voice, 5, (void *)voice->em_ctrlList->data.i);
            break;
        default: {
            commands = func_00016cdc(voice, &input, &output, samples, commands);
            other = voice->em_ctrlList;
            func_00016c38(voice, other->type, (void *)other->data.i);
            break;
        }
        }
        completed = voice->em_ctrlList;
        remaining -= samples;
        next = completed->next;
        output += samples * 2;
        voice->em_ctrlList = next;
        if (!next) voice->em_ctrlTail = 0;
        func_00018dd4((int *)completed);
    }
    commands = func_00016cdc(voice, &input, &output, remaining, commands);
    if (voice->em_delta > voice->em_segEnd) voice->em_delta = voice->em_segEnd;
    return commands;
}
