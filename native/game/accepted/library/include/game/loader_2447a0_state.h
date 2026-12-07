#ifndef OB64_GAME_LOADER_2447A0_STATE_H
#define OB64_GAME_LOADER_2447A0_STATE_H
#include "game/loader_2447a0_path.h"
#include "game/loader_2447a0_slots.h"
#include "game/loader_2447a0.h"

enum { FADE_REMAINING, FADE_DURATION, FADE_REVERSE };

typedef struct {
    s32 sequence, finished;
    u8 *script;
    s16 pc, top, bottom;
    u8 pad12[2];
    float x, y;
    Loader244Slot slots[20];
    Loader244Link links[20];
    s16 alpha, fade[3], elapsed;
    u8 pad8E6[2];
    Loader244Playback playback;
    Loader244Counter *counter;
} Loader244State;

extern Loader244State D_801D7EE0;
#endif
