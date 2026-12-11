#include "common/audio_filter.h"
#include "common/mus_synth.h"

void _init_lpfilter(L4Lowpass *filter);
void *bump_alloc(void *file, int line, void *heap, int count, int size);
extern int D_800A9BB0[], D_800A9C18[], D_800A9CA0[], D_800A9CC8[], D_800A9CF0[], D_800A9D18[];

void func_000161a0(void *destination, void *config, void *heap)
{
    L4Effect *effect;
    int *params;
    u16 sample, tap, index;
    L4Delay *delay;

    effect = bump_alloc(0, 0, heap, 1, sizeof(*effect));
    *(L4Effect **)destination = effect;
    switch (((MusSynConfig *)config)->fxType) {
    case 1: params = D_800A9BB0; break;
    case 2: params = D_800A9C18; break;
    case 5: params = D_800A9CA0; break;
    case 3: params = D_800A9CC8; break;
    case 4: params = D_800A9CF0; break;
    case 6: params = ((MusSynConfig *)config)->params; break;
    default: params = D_800A9D18; break;
    }
    effect->count = params[0];
    effect->length = params[1];
    effect->delays = bump_alloc(0, 0, heap, effect->count, sizeof(L4Delay));
    effect->buffer = bump_alloc(0, 0, heap, effect->length, sizeof(short));
    effect->cursor = effect->buffer;
    index = 2;
    for (sample = 0; sample < effect->length; sample++)
        effect->buffer[sample] = 0;
    for (tap = 0; tap < effect->count; tap++) {
        delay = &effect->delays[tap];
        delay->input = params[index++];
        delay->output = params[index++];
        delay->field0a = params[index++];
        delay->field08 = params[index++];
        delay->field0c = params[index++];
        if (params[index]) {
            delay->rate = 2.0 * ((float)params[index++] / 1000.0f) / ((MusSynConfig *)config)->outputRate;
            delay->depth = ((float)params[index++] / 173123.404906676) *
                           (delay->output - delay->input);
            delay->ratio = 1.0f;
            delay->field18 = 0;
            delay->resample = bump_alloc(0, 0, heap, 1, sizeof(L4Resample));
            delay->resample->state = bump_alloc(0, 0, heap, 1, 32);
            delay->resample->fraction = 0.0f;
            delay->resample->first = 1;
        } else {
            delay->resample = 0;
            index += 2;
        }
        if (params[index]) {
            delay->lowpass = bump_alloc(0, 0, heap, 1, sizeof(L4Lowpass));
            delay->lowpass->state = bump_alloc(0, 0, heap, 1, 8);
            delay->lowpass->cutoff = params[index++];
            _init_lpfilter(delay->lowpass);
        } else {
            delay->lowpass = 0;
            index++;
        }
    }
}
