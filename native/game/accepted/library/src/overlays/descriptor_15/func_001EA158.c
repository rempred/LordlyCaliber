#include "common/types.h"

extern s16 *D_801BA6B4;

s16 func_001EA158(s32 sequence, s32 index, s32 *out1, s32 *out2, s32 *out3,
                  s32 *out4, s32 *out5)
{
    s16 *record = (s16 *)((u8 *)D_801BA6B4 + D_801BA6B4[sequence]);
    record += index * 11;

    if (record[0] != -1) {
        if (out1) *out1 = record[1];
        if (out2) *out2 = record[2];
        if (out3) *out3 = record[3];
        if (out4) *out4 = record[4];
        if (out5) *out5 = record[5];
    }
    return record[0];
}
