#ifndef OB64_GAME_STAGE_MAP_OPTIONS_H
#define OB64_GAME_STAGE_MAP_OPTIONS_H

#include "common/types.h"

extern u8 D_8018F480;
extern u8 D_8018F481;

enum { MAP_OPTION_BYTES = 16 };
extern u8 D_8018F520;
extern u8 D_8018F521;
extern u8 D_8018F522;

/* The map code also indexes these consecutive option bytes from the first slot. */
#define MAP_OPTIONS ((u8 *)(u32)&D_8018F520)

extern s32 D_8018F560;
extern u8 D_8018F564, D_8018F565;
extern s32 D_8018F568;
extern u8 D_8018F56C, D_8018F56D;

#endif
