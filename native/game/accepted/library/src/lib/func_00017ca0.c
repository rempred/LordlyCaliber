#include "common/audio_filter.h"
#include "common/mus_synth.h"

extern AlGlobalsLike *D_800A9E54;
void _init_lpfilter(L4Lowpass *filter);

int func_00017ca0(L4Effect *effect, int selector, int *value)
{
    int parameter = (selector - 2) % 8;
    int setting;
    selector = (selector - 2) / 8;
    setting = *value;
    switch (parameter) {
    case 0: effect->delays[selector].input = setting & ~7; break;
    case 1: effect->delays[selector].output = setting & ~7; break;
    case 3: effect->delays[selector].field08 = setting; break;
    case 2: effect->delays[selector].field0a = setting; break;
    case 4: effect->delays[selector].field0c = setting; break;
    case 5:
        effect->delays[selector].rate = 2.0 * ((float)setting / 1000.0f) / D_800A9E54->outputRate;
        break;
    case 6:
        effect->delays[selector].depth = ((float)setting / 173123.404906676) *
            (effect->delays[selector].output - effect->delays[selector].input);
        break;
    case 7:
        if (effect->delays[selector].lowpass) {
            effect->delays[selector].lowpass->cutoff = setting;
            _init_lpfilter(effect->delays[selector].lowpass);
        }
        break;
    }
    return 0;
}

