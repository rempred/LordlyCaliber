#include "game/stage_map_overlay_load.h"

extern u8 ba0c_icache_start[], ba0c_icache_end[];
extern u8 ba0c_dcache_start[], ba0c_dcache_end[];
extern u8 ba0c_dma_destination[], ba0c_bss_start[], ba0c_bss_end[];
extern u8 D_0018F100[], D_00195410[];
extern s32 D_801F0DE0;
extern s32 D_801F0B94, D_801F0B98, D_801F3618, D_801F3658;
void func_0018F27C(void);

void func_0010BF20(void)
{
    func_800900C0(ba0c_icache_start,
        (u32)ba0c_icache_end - (u32)ba0c_icache_start);
    func_80090010(ba0c_dcache_start,
        (u32)ba0c_dcache_end - (u32)ba0c_dcache_start);
    func_8009DA50((u32)D_0018F100, ba0c_dma_destination,
        (u32)D_00195410 - (u32)D_0018F100);
    if (ba0c_bss_start != ba0c_bss_end) {
        func_80093380(ba0c_bss_start,
            (u32)ba0c_bss_end - (u32)ba0c_bss_start);
    }
    D_801F0DE0 = 0x18;
    D_801F0B94 = 0x74;
    D_801F0B98 = 0x6C;
    D_801F3618 = D_801F3658;
    func_0018F27C();
}
