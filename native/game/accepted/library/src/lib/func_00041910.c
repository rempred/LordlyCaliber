#include "common/types.h"
#include "game/army_records.h"

void func_00041910(int direction)
{
    s32 row;
    LegionRecord *entry;
    for (row = 0; row < 10; row++) {
        entry = &g_legion_records[row];
        switch ((u8)direction) {
        case 0:
            entry->field_0A -= 5;
            break;
        case 1:
            entry->field_0A += 5;
            break;
        }
    }
}
