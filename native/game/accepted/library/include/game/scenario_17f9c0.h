#ifndef OB64_GAME_SCENARIO_17F9C0_H
#define OB64_GAME_SCENARIO_17F9C0_H

#include "common/types.h"
#include "game/cutscene_panels.h"

typedef struct {
    s32 data[0x16];
} Camera;

typedef struct {
    Camera *saved;
    s32 arg;
    s16 timer;
    s16 alpha;
    s16 *alphaPtr;
    s16 unk10;
    s32 unk14;
} Ovl17F9C0Ctx;

extern Camera *D_8018F58C;
extern Ovl17F9C0Ctx *D_8021AF00;
extern u8 D_8021AF04;

void func_0017FA04(void);
void func_0017FAD4(Panel *panel, s32 index);
void func_00181118(void);
s32 func_00181454(float value);
s32 func_00181520(void);
void func_00181648(float matrix[4][4], int index);
void func_0018197C(void);
void func_00181B54(void);

#endif
