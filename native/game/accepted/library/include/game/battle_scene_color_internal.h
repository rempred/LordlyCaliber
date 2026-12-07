#ifndef OB64_GAME_BATTLE_SCENE_COLOR_INTERNAL_H
#define OB64_GAME_BATTLE_SCENE_COLOR_INTERNAL_H

#include "common/types.h"
#include "game/battle_scene_color.h"

static __inline__ int uses_fixed_color(int stage)
{
    switch (stage) {
    case 0x22: case 0x28: case 0x29: case 0x2F:
    case 0x30: case 0x31: case 0x32: case 0x33: case 0x34:
    case 0x35: case 0x36: case 0x37: case 0x38: case 0x39:
        return 1;
    default:
        return 0;
    }
}

static __inline__ int scaled_channel(int channel)
{
    if (channel + 128 < 255) return (u8)(channel + 128);
    return 255;
}

#endif
