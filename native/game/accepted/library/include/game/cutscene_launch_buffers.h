#ifndef OB64_GAME_CUTSCENE_LAUNCH_BUFFERS_H
#define OB64_GAME_CUTSCENE_LAUNCH_BUFFERS_H

#include "common/types.h"

typedef struct {
    s16 remaining, duration;
    u8 red, green, blue, state;
    u8 alpha, target, start, pad0B;
} CutsceneFadeState;

extern void *D_8018FC00;
extern u16 *volatile D_8018FC04;
extern u16 *D_8018FC08;
extern u16 *D_8018FC0C;
extern CutsceneFadeState *g_cutscene_fade_state;

#endif
