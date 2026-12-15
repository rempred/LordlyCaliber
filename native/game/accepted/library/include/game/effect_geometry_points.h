#ifndef OB64_GAME_EFFECT_GEOMETRY_POINTS_H
#define OB64_GAME_EFFECT_GEOMETRY_POINTS_H

#include "common/types.h"

/* Six-byte reader: two unsigned coordinates and two bytes. */
typedef struct E05Point6U16 { u16 x, y; u8 value_04, value_05; } E05Point6U16;

/* Corresponding six-byte producer retains signed coordinate operations. */
typedef struct E05Point6S16 { s16 x, y; u8 value_04, value_05; } E05Point6S16;

extern E05Point6S16 D_80220460;
extern E05Point6S16 D_80220468;

#endif
