#ifndef OB64_GAME_CUTSCENE_AUDIO_ENVELOPE_H
#define OB64_GAME_CUTSCENE_AUDIO_ENVELOPE_H

#include "common/types.h"

typedef struct CutsceneAudioEnvelope {
    s16 step;
    s16 gain;
    s16 remaining;
    s16 route;
} CutsceneAudioEnvelope;

/* The pointer occupies the word at table_00286878 + 0x1C. */
extern CutsceneAudioEnvelope *g_cutscene_audio_envelope;

void cutscene_audio_envelope_start(s32 route, s32 gainIndex, s32 step, s32 duration);
void cutscene_audio_envelope_update(void);

#endif
