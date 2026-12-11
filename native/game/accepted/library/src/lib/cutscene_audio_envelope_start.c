#include "game/cutscene_audio_envelope.h"

typedef struct AudioGainEntry {
    s32 gain;
    u8 unk04[4];
} AudioGainEntry;

extern AudioGainEntry D_800EB2E0[];
extern void *func_00070F30(u32 size);
extern void bzero(void *memory, s32 size);

void cutscene_audio_envelope_start(s32 route, s32 gainIndex, s32 step, s32 duration) {
    s32 halfStep = step / 2;

    if (g_cutscene_audio_envelope == 0) {
        /* Retail passes 4 to both calls before writing the four halfwords. */
        g_cutscene_audio_envelope = func_00070F30(4);
        bzero(g_cutscene_audio_envelope, 4);
        if ((u32)route - 2U < 5U) {
            g_cutscene_audio_envelope->gain = 0x7FFF;
        } else {
            g_cutscene_audio_envelope->gain = D_800EB2E0[gainIndex].gain;
        }
        if (step > 0) {
            /* The gain adjustment wraps before being stored in a halfword. */
            g_cutscene_audio_envelope->gain =
                (u16)g_cutscene_audio_envelope->gain - (u32)halfStep * (u32)duration;
        }
    }
    g_cutscene_audio_envelope->step = halfStep;
    g_cutscene_audio_envelope->remaining = duration;
    g_cutscene_audio_envelope->route = route;
}
