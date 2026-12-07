#include "game/scenario_source_record.h"
extern void bzero(void *destination, s32 length);

u8 func_00041ec0(void)
{
    u8 used[30];
    s32 index;
    Func001957D0SourceRecord *row;

    bzero(used, sizeof(used));
    for (index = 0; index < 30; index++) {
        row = &g_func_001957D0_source_records[index];
        if (row->field_01 & 1)
            used[row->field_00 - 1] = 1;
    }
    for (index = 0; index < 30; index++) {
        if (!used[index])
            break;
    }
    return index + 1;
}
