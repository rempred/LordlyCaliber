#ifndef OB64_OVL03_CURVE_H
#define OB64_OVL03_CURVE_H

typedef struct {
    float t;
    float v;
    float out;
    float in;
    short interp;
} CurveKey;
typedef struct {
    CurveKey *keys;
    short n;
    short slopeMode;
    short pre;
    short post;
} Curve;
float func_000F4AFC(Curve *c, float t);

#endif
