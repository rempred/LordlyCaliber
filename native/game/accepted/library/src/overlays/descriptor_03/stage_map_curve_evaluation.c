/*
 * Evaluate a map camera or transform curve at a given time.
 * Use the CurveKey interpolation mode between keys and the curve's
 * pre and post settings outside the keyed range.
 */
#include "game/ovl03_curve.h"

extern const double D_801AD278, D_801AD280;

float func_000F4AFC(Curve *curve, float time)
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
        inverse = D_801AD278 / (rightTime - leftTime);
        inverseSquared = inverse * inverse;
        cubic = squared * span * inverseSquared;
        quadratic = squared * inverse;
        tangent = cubic - quadratic;
        twiceCubic = 2.0 * cubic * inverse;
        threeSquared = squared * D_801AD280 * inverseSquared;
        return (twiceCubic - threeSquared) * leftValue + leftValue
             + rightValue * (-twiceCubic + threeSquared)
             + leftTangent * (tangent - quadratic + span)
             + rightTangent * tangent;
    }
    return 0.0f;
}
