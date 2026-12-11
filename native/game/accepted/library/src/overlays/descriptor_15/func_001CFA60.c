#include "game/ovl03_curve.h"

extern const double D_801B99B0, D_801B99B8;

float func_001CFA60(Curve *curve, float time)
{
    CurveKey *left, *right;
    int low, high, middle;
    float firstTime, lastTime, period, leftTangent, rightTangent;
    float span, slope, leftValue, rightValue, leftTime, rightTime;
    float squared, inverse, inverseSquared;
    float cubic, quadratic, tangent, twiceCubic, threeSquared;

    CurveKey *before, *after;
    if (!curve || !curve->n) return 0.0f;
    before = curve->keys;
    if (time < before[0].t) {
        switch (curve->pre) {
        case 1:
            if (curve->n == 1) return before[0].v;
            left = before;
            span = left[1].t - left->t;
            if (curve->slopeMode == 1 && span != 0.0) {
                slope = (left[1].v - left->v) / span;
            } else {
                slope = left->in;
            }
            return left->v - (left->t - time) * slope;
        case 0:
            return before[0].v;
        case 2:
            if (curve->n == 1) return before[0].v;
            span = before[0].t;
            lastTime = before[curve->n - 1].t;
            period = lastTime - span;
            while (time < span) time += period;
            break;
        default:
            return 0.0f;
        }
    }
    after = curve->keys;
    if (time >= after[curve->n - 1].t) {
        switch (curve->post) {
        case 0:
            return after[curve->n - 1].v;
        case 1:
            if (curve->n == 1) return after[0].v;
            left = &after[curve->n - 2];
            right = &after[curve->n - 1];
            span = right->t - left->t;
            if (curve->slopeMode == 1 && span != 0.0) {
                slope = (right->v - left->v) / span;
            } else {
                slope = right->out;
            }
            return right->v + (time - right->t) * slope;
        case 2:
            if (curve->n == 1) return after[0].v;
            span = after[curve->n - 1].t;
            firstTime = after[0].t;
            period = span - firstTime;
            while (time > span) time -= period;
            break;
        default:
            return 0.0f;
        }
    }
    low = 1;
    high = curve->n - 1;
    while (low < high) {
        middle = (low + high) / 2;
        left = &curve->keys[middle];
        if (time < left->t) high = middle;
        else low = middle + 1;
    }
    left = &curve->keys[low];
    rightTime = left->t;
    if (time == rightTime) return left->v;
    rightValue = left->v;
    rightTangent = left->in;
    left--;
    leftTime = left->t;
    leftValue = left->v;
    leftTangent = left->out;
    switch (left->interp) {
    case 0:
        return leftValue;
    case 1:
        return leftValue + (rightValue - leftValue) * (time - leftTime) / (rightTime - leftTime);
    case 2:
        span = time - leftTime;
        squared = span * span;
        inverse = D_801B99B0 / (rightTime - leftTime);
        inverseSquared = inverse * inverse;
        cubic = squared * span * inverseSquared;
        quadratic = squared * inverse;
        tangent = cubic - quadratic;
        twiceCubic = 2.0 * cubic * inverse;
        threeSquared = squared * D_801B99B8 * inverseSquared;
        return (twiceCubic - threeSquared) * leftValue + leftValue
             + rightValue * (-twiceCubic + threeSquared)
             + leftTangent * (tangent - quadratic + span)
             + rightTangent * tangent;
    }
    return 0.0f;
}

#include "game/descriptor_15_animation.h"

typedef struct {
    u32 field00, count;
    Curve ***curves;
    u8 pad0C[0x0C];
    float **values;
} CurveInput;

void func_00022e90(float matrix[4][4], float x, float y, float z);

static inline void apply_values(float *values, float matrix[4][4])
{
    func_00022e90(matrix, values[3], values[4], values[5]);
    matrix[0][0] *= values[0];
    matrix[0][1] *= values[0];
    matrix[0][2] *= values[0];
    matrix[1][0] *= values[1];
    matrix[1][1] *= values[1];
    matrix[1][2] *= values[1];
    matrix[2][0] *= values[2];
    matrix[2][1] *= values[2];
    matrix[2][2] *= values[2];
    matrix[3][0] = values[6];
    matrix[3][1] = values[7];
    matrix[3][2] = values[8];
}

static inline void apply_curves(float value, Curve **curves,
                   Descriptor15Transform *output, float *values)
{
    s32 i;
    for (i = 0; i < 10; i++) {
        if (curves[i] != 0) {
            values[i] = func_001CFA60(curves[i], value);
        }
    }
    apply_values(values, output->matrix);
    output->scale = values[9];
}

static void func_001CFE68(s32 argument, CurveInput *input, Descriptor15Transform *output)
{
    float values[10];
    float value = (float)argument / 30.0f;
    u32 item;
    u32 component;
    for (item = 0; item < input->count; item++) {
        for (component = 0; component < 9; component++) {
            values[component] = input->values[item][component];
        }
        values[9] = 1.0f;
        if (input->curves[item] != 0) {
            apply_curves(value, input->curves[item], &output[item], values);
        } else {
            apply_values(values, output[item].matrix);
            output[item].scale = 1.0f;
        }
    }
}
