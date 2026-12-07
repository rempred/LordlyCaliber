#include "common/types.h"

typedef struct { u8 prefix[10]; u8 value; } AdjustmentRow;
extern AdjustmentRow D_801969B8[];

void func_00041910(int direction)
{
    s32 row;
    AdjustmentRow *entry;
    for (row = 0; row < 10; row++) {
        entry = &D_801969B8[row];
        switch ((u8)direction) {
        case 0:
            entry->value -= 5;
            break;
        case 1:
            entry->value += 5;
            break;
        }
    }
}
