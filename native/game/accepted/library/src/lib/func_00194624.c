#include "game/scenario_source_record.h"
#include "game/scenario_18f100_slots.h"

extern u8 D_8021B309, D_8021B2E0;
extern s32 D_801F3658, D_8021B2E8, D_8021B2E4;

void func_00194624(u8 *first, u8 *second)
{
    if (D_8021B2E8 < D_8021B309) {
        if (D_8021B2E4 < D_8021B309) {
            *first = g_func_001957D0_source_records[D_8021B2E0].field_0D[D_8021B2E8];
            *second = g_func_001957D0_source_records[D_8021B2E0].field_0D[D_8021B2E4];
        } else {
            *first = g_func_001957D0_source_records[D_8021B2E0].field_0D[D_8021B2E8];
            *second = g_func_001957D0_source_records[D_801F3658].field_0D[D_8021B2E4 - D_8021B309];
            func_00194C50(D_8021B2E8, D_8021B2E4);
        }
    } else if (D_8021B2E4 < D_8021B309) {
        *first = g_func_001957D0_source_records[D_8021B2E0].field_0D[D_8021B2E4];
        *second = g_func_001957D0_source_records[D_801F3658].field_0D[D_8021B2E8 - D_8021B309];
        func_00194C50(D_8021B2E4, D_8021B2E8);
    } else {
        *first = g_func_001957D0_source_records[D_801F3658].field_0D[D_8021B2E8 - D_8021B309];
        *second = g_func_001957D0_source_records[D_801F3658].field_0D[D_8021B2E4 - D_8021B309];
    }
}
