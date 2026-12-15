#ifndef OB64_GAME_OVL06_SCENE_CALLS_H
#define OB64_GAME_OVL06_SCENE_CALLS_H

#include "common/types.h"

void func_000FDC4C(void *record, void *image, float x, float y, s16 alpha);
void func_000FE290(void *record, float x, float y);
void func_000fbd88(u8 *scene);
void func_000FDE88(u8 *record, float x, float y);

typedef struct ScriptSlot {
    u16 active;
    s16 timer, index, repetitions;
    s32 repeat_pc, pc;
    s16 *script;
} ScriptSlot;

s32 func_00100298(ScriptSlot *slot);
s32 func_001002c8(ScriptSlot *slot);
s32 func_001002f8(ScriptSlot *slot);
s32 func_00100328(ScriptSlot *slot);
s32 func_000fcbd4(ScriptSlot *slot);
s32 func_0010037c(ScriptSlot *slot);
s32 func_00100390(ScriptSlot *slot);
s32 func_001003a4(ScriptSlot *slot);
s32 func_001003b8(ScriptSlot *slot);

#endif
