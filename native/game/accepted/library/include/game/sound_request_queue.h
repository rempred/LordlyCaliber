#ifndef OB64_GAME_SOUND_REQUEST_QUEUE_H
#define OB64_GAME_SOUND_REQUEST_QUEUE_H

#include "common/types.h"

typedef struct {
    u8 command, channel;
    u16 value, priority;
    u8 flags, pad07;
} SoundRequest;

typedef struct {
    u8 state, channel, cost, pad03;
    s32 handle;
} SoundVoice;

typedef struct {
    s32 *handle;
    u16 value;
    u8 command, pad07;
} SoundAction;

extern SoundRequest D_800EB8F0[16];
extern SoundVoice D_800EB970[16];
extern SoundAction D_800EB9F0[];
extern u32 D_800EBAF0;

#endif
