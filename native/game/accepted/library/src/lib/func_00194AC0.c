#include "game/army_records.h"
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
    saved = g_squad_records[D_8021B2E0].items[left];
    g_squad_records[D_8021B2E0].items[left] = g_squad_records[D_801F3658].items[right];
    g_squad_records[D_801F3658].items[right] = saved;
    func_00194C50(D_8021B2E4, D_8021B2E4);
    D_8021B2E8 = -1;
}
