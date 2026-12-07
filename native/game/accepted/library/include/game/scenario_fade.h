#ifndef OB64_GAME_SCENARIO_FADE_H
#define OB64_GAME_SCENARIO_FADE_H

#include "common/types.h"
typedef float f32;
typedef struct {
    f32 persp[5];
    f32 eye[3];
    f32 at[3];
    f32 up[3];
    s32 rest[8];
} Camera;
typedef struct {
    Camera *cam;
    Camera *saved;
} CamSave;
typedef struct {
    void *image;
} TexRef;
typedef struct {
    s16 unk00;
    CamSave cs;
    TexRef tex;
    s16 unk10;
    s16 unk12;
    s16 unk14;
    s16 unk16;
    s16 unk18;
    f32 scaleX;
    f32 scaleY;
    u8 unk24[0xC];
    void *unk30;
    u8 unk34[6];
    s16 alpha;
    f32 unk3C;
    f32 unk40;
    u8 unk44[0x10];
} FadeCtx;

extern FadeCtx *D_80216BE0;
extern u8 D_80216BE4;
extern u16 D_80216F70;

void func_001A3180(void);
void func_001A2CA0(u8 red, u8 green, u8 blue, s32 frames);
s32 func_001A2F38(void);
void func_001A3490(void);

#endif
