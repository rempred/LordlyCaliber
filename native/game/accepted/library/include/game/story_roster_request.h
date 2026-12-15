#ifndef OB64_GAME_STORY_ROSTER_REQUEST_H
#define OB64_GAME_STORY_ROSTER_REQUEST_H

#include "common/types.h"

typedef struct {
    u8 kind, option;
    u16 index;
} StoryRosterRequest;

extern StoryRosterRequest D_8018F320;

#endif
