#ifndef OB64_GAME_STAGE_MAP_DIALOG_CALLS_H
#define OB64_GAME_STAGE_MAP_DIALOG_CALLS_H

#include "common/types.h"

/* This entry returns the slot from the allocation call at ROM 0xEC8A0. */
s32 func_000ec838(u8 windowId, u16 text, u16 x, u16 y,
                  u16 targetX, u16 targetY, s16 packed, u8 flag4, u8 flag8);
s32 func_000ec9ec(u8 window_id);

#endif
