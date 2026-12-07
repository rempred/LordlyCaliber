#include "game/scenario_source_record.h"
#include "game/scenario_18f100_slots.h"

extern u8 D_8021B309, D_8021B2E0, D_801F365B;
extern s32 D_8021B2E8, D_8021B2E4;

void func_00194BA8(void)
{
    u8 record;
    u8 first = D_8021B309;
    u8 saved;

    if (D_8021B2E8 < first) {
        record = D_8021B2E0;
        first = 0;
    } else {
        record = D_801F365B;
    }
    saved = g_func_001957D0_source_records[record].field_0D[D_8021B2E8 - first];
    g_func_001957D0_source_records[record].field_0D[D_8021B2E8 - first] = g_func_001957D0_source_records[record].field_0D[D_8021B2E4 - first];
    g_func_001957D0_source_records[record].field_0D[D_8021B2E4 - first] = saved;
    D_8021B2E8 = -1;
}
