#include "game/scenario_source_record.h"
#include "game/scenario_18f100_slots.h"

extern u8 D_8021B309, D_8021B2E0;
extern s32 D_801F3658, D_8021B2E8, D_8021B2E4;

void func_00194AC0(void)
{
    u8 left, right, saved;

    if (D_8021B2E8 < D_8021B309) {
        left = D_8021B2E8;
        right = D_8021B2E4 - D_8021B309;
    } else {
        left = (u8)D_8021B2E4;
        right = D_8021B2E8 - D_8021B309;
    }
    saved = g_func_001957D0_source_records[D_8021B2E0].field_0D[left];
    g_func_001957D0_source_records[D_8021B2E0].field_0D[left] = g_func_001957D0_source_records[D_801F3658].field_0D[right];
    g_func_001957D0_source_records[D_801F3658].field_0D[right] = saved;
    func_00194C50(D_8021B2E4, D_8021B2E4);
    D_8021B2E8 = -1;
}
