#include "common/audio_filter.h"
#include "common/mus_synth.h"

void _init_lpfilter(L4Lowpass *filter);
typedef struct {
    void *unkA8;
    void *unkAC;
    void *unkB0;
    void *unkB4;
    void *unkB8;
    void *unkBC;
} MusFxState;
extern MusFxState D_800E82A8;
extern AlGlobalsLike *D_800E8298;

void func_000151e0(s32 *params)
{
    L4Effect *effect = (L4Effect *)D_800E8298->unk34->arr[0];
    u16 i, index;
    L4Delay *delay;

    effect->count = params[0];
    effect->length = params[1];
    effect->delays = D_800E82A8.unkA8;
    effect->buffer = D_800E82A8.unkAC;
    effect->cursor = effect->buffer;
    index = 2;
    for (i = 0; i < effect->length; i++)
        effect->buffer[i] = 0;
    for (i = 0; i < effect->count; i++) {
        delay = &effect->delays[i];
        delay->input = params[index++];
        delay->output = params[index++];
        delay->field0a = params[index++];
        delay->field08 = params[index++];
        delay->field0c = params[index++];
        if (params[index]) {
            delay->rate = 2.0 * ((float)params[index++] / 1000.0f) / D_800E8298->outputRate;
            delay->depth = ((float)params[index++] / 173123.404906676) *
                           (delay->output - delay->input);
            delay->ratio = 1.0f;
            delay->field18 = 0;
            delay->resample = D_800E82A8.unkB0;
            delay->resample->state = D_800E82A8.unkB4;
            delay->resample->fraction = 0.0f;
            delay->resample->first = 1;
        } else {
            delay->resample = 0;
            index += 2;
        }
        if (params[index]) {
            delay->lowpass = D_800E82A8.unkB8;
            delay->lowpass->state = D_800E82A8.unkBC;
            delay->lowpass->cutoff = params[index++];
            _init_lpfilter(delay->lowpass);
        } else {
            delay->lowpass = 0;
            index++;
        }
    }
}
