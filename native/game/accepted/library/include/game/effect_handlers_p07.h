#ifndef GAME_EFFECT_HANDLERS_P07_H
#define GAME_EFFECT_HANDLERS_P07_H

#include "common/types.h"

/* Numerical state views describe observed accesses, not allocation extents. */
struct P07State728C0;
struct P07State72A2C;
struct P07State72B8C;
struct P07State72CB8;
struct P07State72DFC;
struct P07State72F50;
struct P07State73180;
struct P07State7351C;
struct P07State7370C;
struct P07State73800;
struct P07State738F0;
struct P07State739E0;
struct P07State73AD8;
struct P07State73BD0;
struct P07State73CC0;
struct P07State73EDC;

typedef struct P07Row7351C {
    s16 value_00, value_02;
    float value_04, value_08, value_0C;
} P07Row7351C;

extern s32 p07_data_80220AA0[];
extern s32 p07_data_80220AAC[];
extern s32 p07_data_80220AB4[];
extern P07Row7351C p07_data_80220AC0[];
extern s32 p07_data_80220AF0[];
extern s32 p07_data_80220AF8[];
extern s32 p07_data_80220B00[];
extern s32 p07_data_80220B08[];
extern s32 p07_data_80220B10[];
extern s32 p07_data_80220B1C[];
extern s32 p07_data_80220B24[];
extern s32 p07_data_80220B30[];
extern s32 p07_data_80220B38[];

s32 func_002728C0(u16 message, struct P07State728C0 *state);
s32 func_00272A2C(u16 message, struct P07State72A2C *state);
void func_00272B8C(u16 message, struct P07State72B8C *state);
s32 func_00272CB8(u16 message, struct P07State72CB8 *state);
s32 func_00272DFC(u16 message, struct P07State72DFC *state);
s32 func_00272F50(u16 message, struct P07State72F50 *state);
s32 func_00273180(u16 message, struct P07State73180 *state);
s32 func_0027351C(u16 message, struct P07State7351C *state);
s32 func_0027370C(u16 message, struct P07State7370C *state);
s32 func_00273800(u16 message, struct P07State73800 *state);
s32 func_002738F0(u16 message, struct P07State738F0 *state);
s32 func_002739E0(u16 message, struct P07State739E0 *state);
s32 func_00273AD8(u16 message, struct P07State73AD8 *state);
s32 func_00273BD0(u16 message, struct P07State73BD0 *state);
s32 func_00273CC0(u16 message, struct P07State73CC0 *state);
s32 func_00273EDC(u16 message, struct P07State73EDC *state);

#endif
