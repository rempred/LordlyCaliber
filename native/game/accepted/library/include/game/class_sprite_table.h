#ifndef OB64_GAME_CLASS_SPRITE_TABLE_H
#define OB64_GAME_CLASS_SPRITE_TABLE_H

#include "common/types.h"

typedef struct {
    u16 sprite[2];
    u8 flags;
} ClassSpriteInfo;

extern ClassSpriteInfo g_class_sprite_table[];

#endif
