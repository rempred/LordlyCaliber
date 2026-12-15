#ifndef OB64_DESCRIPTOR_15_ANIMATION_CALLS_H
#define OB64_DESCRIPTOR_15_ANIMATION_CALLS_H

#include "game/descriptor_15_animation.h"
#include "game/ovl03_curve.h"

typedef struct {
    u32 field00, count;
    Curve ***curves;
    u16 (*records)[5];
    void *field_10;
    u32 *field_14;
    float **values;
} CurveInput;

typedef struct {
    float m[4][4];
    s32 pad;
} MtxCE;

float func_001CFA60(Curve *curve, float time);
void func_001CFE68(s32 frame, CurveInput *set, Descriptor15Transform *transforms);
void campaign_compose_linked_transforms(void *animation, SkelCE *set, MtxCE *matrix);

#endif
