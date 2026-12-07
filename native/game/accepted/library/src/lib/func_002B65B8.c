#include "game/dispatch_path.h"

void func_002B65B8(s32 *record, float *point_x, float *point_y, s32 count,
                   s32 anchor_count, float *anchor_x, float *anchor_y)
{
    s32 index;
    record[8] = 0;
    ((s32 *)((u32)record + (anchor_count << 2)))[7] = count - 1;
    for (index = 1; index < anchor_count - 1; index++) {
        record[8 + index] = func_002B6F40(anchor_x[index], anchor_y[index],
                                        point_x, point_y, count);
    }
}
