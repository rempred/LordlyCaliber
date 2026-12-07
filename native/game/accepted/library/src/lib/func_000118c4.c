#include "game/sound_mix_calls.h"
void func_000118c4(int arg0, int arg1) {
    if (arg0 & 1) {
        *(signed short *)0x800B181C = arg1;
    }
    if (arg0 & 2) {
        *(signed short *)0x800B181E = arg1;
    }
}
