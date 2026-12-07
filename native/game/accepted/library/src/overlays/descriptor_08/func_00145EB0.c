#include "common/types.h"

extern const double D_801FD8E0;
extern const double D_801FD8E8;
extern const double D_801FD8F0;
extern const double D_801FD8F8;
extern const double D_801FD900;
extern const double D_801FD908;
extern const double D_801FD910;
extern const double D_801FD918;
extern const double D_801FD920;
extern const double D_801FD928;
extern const double D_801FD930;
extern const double D_801FD938;
extern const double D_801FD940;
extern const double D_801FD948;
extern const double D_801FD950;

s32 func_00145EB0(float angle)
{
    double boundary = D_801FD8E0;
    if (boundary <= angle || angle < (boundary = D_801FD8E8)) {
        return 2;
    }
    if (boundary <= angle) {
        boundary = D_801FD8F0;
        if (angle < boundary) {
            return 3;
        }
    } else {
        boundary = D_801FD8F8;
    }
    if (boundary <= angle) {
        boundary = D_801FD900;
        if (angle < boundary) {
            return 4;
        }
    } else {
        boundary = D_801FD908;
    }
    if (boundary <= angle) {
        boundary = D_801FD910;
        if (angle < boundary) {
            return 5;
        }
    } else {
        boundary = D_801FD918;
    }
    if (boundary <= angle) {
        boundary = D_801FD920;
        if (angle < boundary) {
            return 6;
        }
    } else {
        boundary = D_801FD928;
    }
    if (boundary <= angle) {
        boundary = D_801FD930;
        if (angle < boundary) {
            return 7;
        }
    } else {
        boundary = D_801FD938;
    }
    if (boundary <= angle) {
        boundary = D_801FD940;
        if (angle < boundary) {
            return 0;
        }
    } else {
        boundary = D_801FD948;
    }
    if (boundary <= angle && angle < D_801FD950) {
        return 1;
    }
    return 0;
}
