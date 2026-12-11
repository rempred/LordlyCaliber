#include "game/sound_mix_calls.h"
typedef signed short s16;
typedef signed int s32;
typedef struct {
    s16 h0;
    s16 h2;
    s16 h4;
    s16 h6;
} St8C4;
extern St8C4 *g_cutscene_audio_envelope;
void *func_000016C4(void *p);
void cutscene_audio_envelope_clear(void) {
    func_000016C4(g_cutscene_audio_envelope);
    g_cutscene_audio_envelope = ((void *)0);
    func_000118c4(1, 0x7FFF);
}
