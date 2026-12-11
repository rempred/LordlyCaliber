#ifndef OB64_ARMY_ORG_SIX_COLUMN_PROJECTION_H
#define OB64_ARMY_ORG_SIX_COLUMN_PROJECTION_H

#include "common/types.h"

extern int __builtin_abs(int value);

static inline void army_org_project_six_column_slot(float *x, float *y, s32 index)
{
    s32 quotient, remainder, slot;
    s32 group_start;
    float column, row;

    if (index < 0) {
        quotient = index / 6;
        remainder = index - quotient * 6;
        if (remainder) {
            remainder = __builtin_abs(remainder);
            slot = 6 - remainder;
        } else {
            slot = 0;
        }
    } else {
        slot = index % 6;
    }
    group_start = index;
    if (index < 0) {
        group_start = (s32)((u32)((index + 1) / 6 - 1) * 6u);
    }
    index = group_start;
    column = index / 6;
    row = 5 - slot;
    *x = 10.0f - column * 36.0f + row * 15.0f + 0.5f;
    *y = row * 25.0f + -5.0f + column * 10.0f + 0.5f;
}

#endif
