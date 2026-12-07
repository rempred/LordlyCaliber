#include "game/scenario_source_record.h"
extern u8 D_801977D8[];

void func_00042050(u8 selected)
{
    s32 largest = 0;
    s32 index;
    for (index = 0; index < 30; index++) {
        if ((g_func_001957D0_source_records[index].field_01 & 1) && index != selected) {
            s32 value = D_801977D8[index];
            if (value < 30) {
                if (largest < value)
                    largest = value;
            }
        }
    }
    D_801977D8[selected] = largest + 1;
}
