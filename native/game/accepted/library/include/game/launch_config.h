#ifndef OB64_GAME_LAUNCH_CONFIG_H
#define OB64_GAME_LAUNCH_CONFIG_H

#include "common/types.h"

typedef struct Func0004ED60Launch {
    s16 terminal_class;
    s16 environment;
    s16 field_4;
    s16 field_6;
} Func0004ED60Launch;

s32 cutscene_read_launch_config(s32 selector, Func0004ED60Launch *launch);

#endif
